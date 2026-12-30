/* scale.c - see scale.h */
#include <string.h>
#include "scale.h"

const char *const picture_mode_names[PICTURE_MODES] = { "EXACT", "4:3", "FULL", "FIT" };

const char *const filter_names[FILTER_MODES] = { "NEAREST", "LINEAR", "SHARP" };
const char *const scanline_names[SCANLINE_MODES] = { "OFF", "LIGHT", "STRONG" };
const char *const desktop_resolution_names[DESKTOP_RESOLUTIONS] = { "CUSTOM", "640X480", "960X720", "1280X960", "1920X1080" };
const char *const handheld_resolution_names[HANDHELD_RESOLUTIONS] = { "400X240", "320X240", "256X192" };

void desktop_resolution(int mode, int *width, int *height)
{
    static const int sizes[DESKTOP_RESOLUTIONS][2] = {{0,0},{640,480},{960,720},{1280,960},{1920,1080}};
    if (mode < 0 || mode >= DESKTOP_RESOLUTIONS) mode = 0;
    *width = sizes[mode][0];
    *height = sizes[mode][1];
}

void handheld_resolution(int mode, int *width, int *height)
{
    static const int sizes[HANDHELD_RESOLUTIONS][2] = {{400,240},{320,240},{256,192}};
    if (mode < 0 || mode >= HANDHELD_RESOLUTIONS) mode = 0;
    *width = sizes[mode][0];
    *height = sizes[mode][1];
}

unsigned scanline_alpha(int strength, int row)
{
    return !(row & 1) ? 0 : strength == SCANLINES_LIGHT ? 64 : strength == SCANLINES_STRONG ? 128 : 0;
}

void picture_place(int screen_width, int screen_height, int picture_width, int picture_height, int mode, int *left, int *top, int *width,
                   int *height)
{
    int wide = 4, high = 3, times = 1;

    if (mode == PICTURE_EXACT && (picture_width > screen_width || picture_height > screen_height))
        mode = PICTURE_FIT;
    switch (mode) {
    case PICTURE_EXACT:
        while (picture_width * (times + 1) <= screen_width && picture_height * (times + 1) <= screen_height)
            times++;
        *width = picture_width * times;
        *height = picture_height * times;
        break;
    case PICTURE_FIT:
        wide = picture_width;
        high = picture_height;
        /* fall through */
    case PICTURE_4_3:
        *height = screen_height;
        *width = screen_height * wide / high;
        if (*width > screen_width) {
            *width = screen_width;
            *height = screen_width * high / wide;
        }
        break;
    default:
        *width = screen_width;
        *height = screen_height;
    }
    if (*width > screen_width)                            /* a screen that is smaller than the picture */
        *width = screen_width;
    if (*height > screen_height)
        *height = screen_height;
    *left = (screen_width - *width) / 2;
    *top = (screen_height - *height) / 2;
}

/* The pixel number "at" of so many covers the picture from at * from / to to (at + 1) * from / to. */
static void make_steps(struct ScalerStep *steps, int from, int to, int filter)
{
    enum { WHOLE = 32 };

    for (int at = 0; at < to; at++) {
        int start = at * from, end = start + from, pixel = start / to, border = (pixel + 1) * to;
        if (filter == FILTER_NEAREST) {
            steps[at].from = ((2 * at + 1) * from) / (2 * to);
            steps[at].share = 0;
            continue;
        }
        if (filter == FILTER_LINEAR || from > to) {
            int center = (2 * at + 1) * from - to;
            int denominator = 2 * to;
            if (center <= 0) { pixel = 0; steps[at].share = 0; }
            else if (center >= (from - 1) * denominator) { pixel = from - 1; steps[at].share = 0; }
            else { pixel = center / denominator; steps[at].share = (center % denominator) * WHOLE / denominator; }
            steps[at].from = pixel;
            continue;
        }
        steps[at].from = pixel;
        steps[at].share = end > border && pixel + 1 < from ? (end - border) * WHOLE / from : 0;
    }
}

int scaler_prepare(struct Scaler *s, int screen_width, int screen_height, int picture_width, int picture_height, int mode)
{
    return scaler_prepare_display(s, screen_width, screen_height, picture_width, picture_height, mode, FILTER_SHARP, SCANLINES_OFF, 0);
}

int scaler_prepare_display(struct Scaler *s, int screen_width, int screen_height, int picture_width, int picture_height,
                           int mode, int filter, int scanlines, int resolution)
{
    if (s->screen_width == screen_width && s->screen_height == screen_height && s->picture_width == picture_width &&
        s->picture_height == picture_height && s->mode == mode && s->filter == filter && s->scanlines == scanlines && s->resolution == resolution)
        return 0;
    s->screen_width = screen_width;
    s->screen_height = screen_height;
    s->picture_width = picture_width;
    s->picture_height = picture_height;
    s->mode = mode;
    s->filter = filter;
    s->scanlines = scanlines;
    s->resolution = resolution;
    int vw, vh;
    handheld_resolution(resolution, &vw, &vh);
    if (vw > screen_width) vw = screen_width;
    if (vh > screen_height) vh = screen_height;
    picture_place(vw, vh, picture_width, picture_height, mode, &s->left, &s->top, &s->width, &s->height);
    s->left += (screen_width - vw) / 2;
    s->top += (screen_height - vh) / 2;
    make_steps(s->column, picture_width, s->width, filter);
    make_steps(s->row, picture_height, s->height, filter);
    return 1;
}

/* The three parts of a colour with room between them, so that one multiplication does for all: 00000GGGGGG00000RRRRR000000BBBBB */
enum { PARTS = 0x07E0F81F };

static inline uint32_t spread(uint32_t colour)
{
    return (colour & 0xFC00) << 11 | (colour & 0xF8) << 8 | (colour >> 19 & 0x1F);
}

static inline uint32_t mix(uint32_t one, uint32_t other, uint32_t share)
{
    return (one * (32 - share) + other * share) >> 5 & PARTS;
}

static inline uint16_t together(uint32_t parts)
{
    return parts | parts >> 16;
}

void scaler_draw(const struct Scaler *s, const uint32_t *picture, uint16_t *screen, int first, int last)
{
    int pitch = s->picture_width;

    for (int x = first; x < last && x < s->width; x++) {
        const uint32_t *from = picture + s->column[x].from;
        uint32_t share = s->column[x].share;
        uint16_t *out = screen + (s->left + x) * s->screen_height + s->screen_height - 1 - s->top;

        if (share)
            for (int y = 0; y < s->height; y++) {
                const uint32_t *here = from + s->row[y].from * pitch;
                uint32_t colour = mix(spread(here[0]), spread(here[1]), share);
                if (s->row[y].share)
                    colour = mix(colour, mix(spread(here[pitch]), spread(here[pitch + 1]), share), s->row[y].share);
                if (s->scanlines && (y & 1))
                    colour = mix(colour, 0, s->scanlines == SCANLINES_LIGHT ? 8 : 16);
                *out-- = together(colour);
            }
        else
            for (int y = 0; y < s->height; y++) {
                const uint32_t *here = from + s->row[y].from * pitch;
                uint32_t colour = spread(here[0]);
                if (s->row[y].share && here[0] != here[pitch])
                    colour = mix(colour, spread(here[pitch]), s->row[y].share);
                if (s->scanlines && (y & 1))
                    colour = mix(colour, 0, s->scanlines == SCANLINES_LIGHT ? 8 : 16);
                *out-- = together(colour);
            }
    }
}
