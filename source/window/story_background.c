/*
 * story_background.c - the map stays to be seen behind the pictures of the story.
 *
 * In the original the pictures of a conversation open above the map like windows, and when they close, the map is there again.  The GBA
 * version showed the same pictures on a black screen, after a white one and a broken one.  It keeps what stands behind the pictures in the
 * first page of the picture memory (06000000) and begins every new page with it; there was nothing but black in it.  So all we have to do
 * is to put the picture of the map there when the first picture opens.  map_picture.c makes it in a few frames.
 *
 * If the map is not to be seen in this moment, because the scene has faded to black, everything stays as it was: the background is black.
 */
#include "original.h"

#define SCREEN_MODE (*(volatile u16 *)0x04000000)
#define SCREEN_EFFECT (*(volatile u16 *)0x04000050)
#define SCREEN_COLOURS ((volatile u32 *)0x05000000)
#define CAMERA ((const volatile u32 *)0x020240E4)       /* x and y: which dot of the map is our upper left one */
#define PICTURE_X (*(volatile u32 *)0x02024398)         /* the same for the picture of the map; map_picture.c puts the people there */
#define PICTURE_Y (*(volatile u32 *)0x0202439C)
#define SHOW_MAP_PICTURE ((void (*)(u32, u32))0x08852174)               /* map and people, on the page and on the screen */
#include "story_capture.h"
#define OPEN_PICTURES (*(volatile u32 *)0x02024314)
#define PICTURE_IS_KEPT (*(volatile u8 *)0x02028F70)    /* in the second page; soon something else will be there */

static int map_is_visible(void)
{
    enum { MODE = 7, LAYERS = 0xF00, EFFECT = 0xC0, COLOURS_OF_MAP = 64 / 2 };
    u32 colours = 0;

    for (u32 i = 0; i < COLOURS_OF_MAP; i++)
        colours |= SCREEN_COLOURS[i];
    return !(SCREEN_MODE & MODE) && SCREEN_MODE & LAYERS && !(SCREEN_EFFECT & EFFECT) && colours;
}

/* The first picture of a scene is going to open. */
void story_begins(void)
{
    if (STORY_IS_OPEN || !map_is_visible())
        return;
    PICTURE_X = CAMERA[0];
    PICTURE_Y = CAMERA[1];
    STORY_IS_OPEN = CAPTURING_MAP;
    SHOW_MAP_PICTURE(PICTURE_X, PICTURE_Y);
    PICTURE_IS_KEPT = 0;
    OPEN_PICTURES = 0;
    STORY_IS_OPEN = 1;                                  /* the game does not make the background black any more */
}
