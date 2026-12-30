/* scale.h - a picture of any game on a screen of another size.
 *
 * Each pixel of the screen shows what it covers of the picture: one pixel in most places, a mixture of two where a border runs through
 * it.  So letters stay sharp, and no line is twice as thick as the next one. */
#ifndef SCALE_H
#define SCALE_H
#include <stdint.h>

enum PictureMode { PICTURE_EXACT, PICTURE_4_3, PICTURE_FULL, PICTURE_FIT, PICTURE_MODES };
extern const char *const picture_mode_names[PICTURE_MODES];

enum TextureFilter { FILTER_NEAREST, FILTER_LINEAR, FILTER_SHARP, FILTER_MODES };
enum Scanlines { SCANLINES_OFF, SCANLINES_LIGHT, SCANLINES_STRONG, SCANLINE_MODES };
enum { DESKTOP_RESOLUTIONS = 5, HANDHELD_RESOLUTIONS = 3 };
extern const char *const filter_names[FILTER_MODES], *const scanline_names[SCANLINE_MODES];
extern const char *const desktop_resolution_names[DESKTOP_RESOLUTIONS], *const handheld_resolution_names[HANDHELD_RESOLUTIONS];
void desktop_resolution(int mode, int *width, int *height);
void handheld_resolution(int mode, int *width, int *height);
unsigned scanline_alpha(int strength, int row);

enum { MOST_SCREEN_WIDTH = 400, MOST_SCREEN_HEIGHT = 240 };

struct Scaler {
    int screen_width, screen_height, picture_width, picture_height, mode, filter, scanlines, resolution;
    int left, top, width, height;             /* where the picture is on the screen */
    struct ScalerStep { uint16_t from, share; } column[MOST_SCREEN_WIDTH], row[MOST_SCREEN_HEIGHT];         /* share of the next one, of 32 */
};

/* Where the picture goes, in any screen.  EXACT makes it as many times larger as fits; 4:3 has the shape of the television for which
 * these games were made.  FIT is as large as it can be with square pixels. */
void picture_place(int screen_width, int screen_height, int picture_width, int picture_height, int mode, int *left, int *top, int *width,
                   int *height);

/* Does nothing if it is prepared for this already; returns 1 if the screen has to be cleared. */
int scaler_prepare(struct Scaler *s, int screen_width, int screen_height, int picture_width, int picture_height, int mode);

int scaler_prepare_display(struct Scaler *s, int screen_width, int screen_height, int picture_width, int picture_height,
                           int mode, int filter, int scanlines, int resolution);

/* picture: 0xBBGGRR, row by row.  screen: RRRRRGGGGGGBBBBB, column by column and each one from the bottom to the top, as the screens of
 * the Nintendo 3DS want it.  Only the columns first to last - 1 of the picture's place are drawn, so that two processors can share. */
void scaler_draw(const struct Scaler *s, const uint32_t *picture, uint16_t *screen, int first, int last);
#endif
