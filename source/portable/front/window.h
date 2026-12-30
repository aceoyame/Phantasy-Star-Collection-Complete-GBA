/* window.h - what the program needs from the computer: a window, a loudspeaker, a keyboard, a clock.
 * There are two versions, window_sdl.c for nearly every system and window_windows.c, which needs nothing but Windows. */
#ifndef WINDOW_H
#define WINDOW_H
#include "collection.h"

struct WindowInput {
    unsigned buttons;                         /* of the GBA, see gba_memory.h */
    int leave, close;                         /* Esc; the window was closed */
    int next_picture, other_screen, next_filter, next_scanlines, next_resolution;           /* F2: another size of the picture; F11: full screen or window */
};

int window_open(void);                        /* 0: it did not work */
void window_close(void);
void window_title(const char *title);
void window_complain(const char *text);       /* also before window_open() */
const char *window_ask_for_rom(void);         /* path of a file that the player chooses, or 0; before window_open() */
struct WindowInput window_input(void);
void window_set_picture(int mode);            /* enum PictureMode in scale.h */
void window_set_full_screen(int on);
void window_set_filter(int mode);
void window_set_scanlines(int mode);
void window_set_resolution(int mode);

/* Shows a picture, plays a sound, and waits until the next frame is due. */
void window_show(const uint32_t *picture, const struct Frame *frame, const int16_t *sound);
/* How many milliseconds the next picture stays.  waiting = samples that the loudspeaker has not played yet, wanted = how many should be
 * waiting.  The clock of a loudspeaker never agrees with that of the computer: after some minutes the sound would run dry or pile up, and
 * both can be heard.  Half a percent more or less speed cannot be seen. */
static inline double time_of_picture(int waiting, int wanted)
{
    double normal = 1000 / FRAMES_PER_SECOND;

    return waiting < wanted ? normal * 0.995 : waiting > wanted + SAMPLES_PER_SECOND / 30 ? normal * 1.005 : normal;
}
#endif
