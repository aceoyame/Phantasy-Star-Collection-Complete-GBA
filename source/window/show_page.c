/*
 * show_page.c - brings a finished page to the screen between two pictures, so that nobody sees half of it.
 *
 * Menus, windows and the pictures of the story are put together in memory (0202A000, one byte for each dot) and then copied to the picture
 * memory.  The game switched off the layers of the map first, waited for the end of the picture and copied; but in the middle of that
 * the interrupt of the sound took a third of a frame, and so there was always a picture with garbage or with a torn edge in it.
 *
 * The time between two pictures is just long enough for the whole page: 62 lines of 68.  So we begin exactly at line 160, and the sound
 * has to wait until we are ready.  That does no harm: repairs/psiv_sound_blocks.s.
 */
#include "original.h"
#include "story_capture.h"

#define REGISTER(address) (*(volatile u16 *)(0x04000000 + (address)))
#define LONG_REGISTER(address) (*(volatile u32 *)(0x04000000 + (address)))
enum { SCREEN_MODE = 0x00, LINE_NOW = 0x06, LAYER_2 = 0x0C, TURNS = 0x20, PLACE = 0x28, DMA_0 = 0xB8, DMA_3 = 0xD4, INTERRUPTS = 0x208 };

#define PAGE 0x0202A000
#define PAGE_COLOURS 0x02023400
#define COLOURS 0x05000000
#define COLOURS_OF_SPRITES 0x05000200
#define FIRST_PAGE 0x06000000
#define SECOND_PAGE 0x0600A000
#define WAIT_FOR_PICTURE ((void (*)(void))0x088694E0)
#define MAP_LAYERS ((volatile u8 *)0x02028F59)          /* three of them: 1 while the layers show the map */
#define PICTURE_IS_KEPT (*(volatile u8 *)0x02028F70)    /* in the second page */

enum { PAGE_WORDS = SCREEN_W * SCREEN_H / 4, COLOUR_WORDS = 128, SPRITE_WORDS = 256 };
enum { WORDS = 0x84000000, FROM_ONE_PLACE = 0x01000000 };
enum { SHOW_FIRST_PAGE = 0x1444, SHOW_SECOND_PAGE = 0x1454 };                /* mode 4, layer 2 and sprites */
enum { LAST_LINE = SCREEN_H - 1, BEGIN = SCREEN_H, LATEST_BEGIN = SCREEN_H + 1, NOT_SHOWN = 160 };

static void copy_words(u32 from, u32 to, u32 control)
{
    LONG_REGISTER(DMA_3) = from;
    LONG_REGISTER(DMA_3 + 4) = to;
    LONG_REGISTER(DMA_3 + 8) = control;
    (void)LONG_REGISTER(DMA_3 + 8);
}

/* Returns when a picture has just ended, with interrupts switched off. */
static void wait_for_line_160(void)
{
    WAIT_FOR_PICTURE();                                 /* does what the game does between two pictures; often there is time left */
    u32 line = REGISTER(LINE_NOW);
    if (line != BEGIN && line != LATEST_BEGIN)
        while (REGISTER(LINE_NOW) != LAST_LINE)
            ;
    REGISTER(INTERRUPTS) = 0;
    while (REGISTER(LINE_NOW) == LAST_LINE)
        ;
}

/* Before the first panel is unpacked its CELLS workspace is idle.
 * Deduplicate on first use only. Colour zero stays transparent. The panel
 * renderer owns indices 0..63. Neither the mirror nor OBJ colours are dimmed. */
#define STORY_PALETTE ((u16 *)0x02022000)
enum { BACKDROP_FIRST = 64 };
static u8 nearest_backdrop(const u16 *palette, u32 count, u16 target)
{
    u32 tr = target & 31, tg = target >> 5 & 31, tb = target >> 10 & 31;
    u32 best = 0, best_dist = 0xFFFFFFFFu;

    for (u32 i = 0; i < count; i++) {
        u16 c = palette[i];
        int dr = (int)(c & 31) - (int)tr;
        int dg = (int)(c >> 5 & 31) - (int)tg;
        int db = (int)(c >> 10 & 31) - (int)tb;
        u32 dist = (u32)(dr * dr + dg * dg + db * db);
        if (dist < best_dist) {
            best_dist = dist;
            best = i;
        }
    }
    return (u8)(BACKDROP_FIRST + best);
}

static void dim_map(void)
{
    const u16 *original = (const u16 *)PAGE_COLOURS;
    u8 *index = (u8 *)(STORY_PALETTE + 256);
    u8 *pixels = (u8 *)PAGE;
    unsigned next = 64;
    for (unsigned i = 0; i < 256; i++) {
        index[i] = 0;
        STORY_PALETTE[i] = 0;
    }
    for (unsigned i = 0; i < SCREEN_W * SCREEN_H; i++) {
        unsigned old = pixels[i];
        if (!old)
            continue;
        if (!index[old]) {
            unsigned colour = (original[old] & 0x7BDE) >> 1;
            unsigned j = 64;
            while (j < next && STORY_PALETTE[j] != colour)
                j++;
            if (j == next) {
                if (next < 256)
                    STORY_PALETTE[next++] = colour;
                else
                    j = nearest_backdrop(STORY_PALETTE + 64, 192, colour);
            }
            index[old] = j;
        }
        pixels[i] = index[old];
    }
}

static void show(u32 page, u32 mode)
{
    volatile u32 not_shown = NOT_SHOWN;                 /* a sprite in this line is below the picture */

    int capture = mode == SHOW_FIRST_PAGE && STORY_IS_OPEN == CAPTURING_MAP;
    if (capture)
        dim_map();
    wait_for_line_160();
    MAP_LAYERS[0] = MAP_LAYERS[1] = MAP_LAYERS[2] = 0;
    LONG_REGISTER(DMA_0) = 0;                           /* it moved the lines of the map */
    copy_words((u32)&not_shown, 0x07000000, WORDS | FROM_ONE_PLACE | SPRITE_WORDS);
    copy_words(PAGE, page, WORDS | PAGE_WORDS);
    /* The hidden first page and upper BG colours survive each panel.
     * Normal first-page draws restore both complete palettes. */
    copy_words(capture ? (u32)STORY_PALETTE : PAGE_COLOURS, COLOURS,
               WORDS | (mode == SHOW_SECOND_PAGE ? 32 : COLOUR_WORDS));
    if (mode == SHOW_FIRST_PAGE)
        copy_words(PAGE_COLOURS, COLOURS_OF_SPRITES, WORDS | COLOUR_WORDS);
    REGISTER(LAYER_2) = 3;
    LONG_REGISTER(TURNS) = 0x100;                       /* not turned and not enlarged */
    LONG_REGISTER(TURNS + 4) = 0x100 << 16;
    LONG_REGISTER(PLACE) = 0;
    LONG_REGISTER(PLACE + 4) = 0;
    REGISTER(SCREEN_MODE) = mode;
    REGISTER(INTERRUPTS) = 1;
}

/* Instead of 088280AC: menus and windows. */
void show_page(void) { show(FIRST_PAGE, SHOW_FIRST_PAGE); }

/* Instead of 0904FE40: the pictures of the story.  The first page keeps what stands behind them. */
void show_story_page(void)
{
    PICTURE_IS_KEPT = 0;
    show(SECOND_PAGE, SHOW_SECOND_PAGE);
}
