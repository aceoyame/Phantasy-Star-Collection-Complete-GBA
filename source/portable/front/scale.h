/* scale.h - a picture of any game on a screen of another size.
 *
 * Each pixel of the screen shows what it covers of the picture: one pixel in most places, a mixture of two where a border runs through
 * it.  So letters stay sharp, and no line is twice as thick as the next one. */
#ifndef SCALE_H
#define SCALE_H
#include <stdint.h>

enum PictureMode { PICTURE_EXACT, PICTURE_4_3, PICTURE_FULL, PICTURE_FIT, PICTURE_MODES };
extern const char *const picture_mode_names[PICTURE_MODES];

enum { MOST_SCREEN_WIDTH = 400, MOST_SCREEN_HEIGHT = 240 };

struct Scaler {
    int screen_width, screen_height, picture_width, picture_height, mode;
    int left, top, width, height;             /* where the picture is on the screen */
    struct ScalerStep { uint16_t from, share; } column[MOST_SCREEN_WIDTH], row[MOST_SCREEN_HEIGHT];         /* share of the next one, of 32 */
};

/* Where the picture goes, in any screen.  EXACT makes it as many times larger as fits; 4:3 has the shape of the television for which
 * these games were made (the lists keep that of the GBA).  FIT is as large as it can be with square pixels. */
void picture_place(int screen_width, int screen_height, int picture_width, int picture_height, int mode, int *left, int *top, int *width,
                   int *height);

/* Does nothing if it is prepared for this already; returns 1 if the screen has to be cleared. */
int scaler_prepare(struct Scaler *s, int screen_width, int screen_height, int picture_width, int picture_height, int mode);

/* picture: 0xBBGGRR, row by row.  screen: RRRRRGGGGGGBBBBB, column by column and each one from the bottom to the top, as the screens of
 * the Nintendo 3DS want it.  Only the columns first to last - 1 of the picture's place are drawn, so that two processors can share. */
void scaler_draw(const struct Scaler *s, const uint32_t *picture, uint16_t *screen, int first, int last);
#endif
