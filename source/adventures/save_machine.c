/* save_machine.c - the save menu of the adventures on the GBA: the window is made of three sprites, and the native code of the game
 * waits until it is closed. */
#include "save_menu.h"

/* ---- the save memory: only byte by byte, and only by code that does not run from the cartridge --------------------- */

/* loop: ldrb r3,[r1] / strb r3,[r0] / adds r1,#1 / adds r0,#1 / subs r2,#1 / bne loop / bx lr */
static const u16 copy_code[8] __attribute__((aligned(4))) = { 0x780B, 0x7003, 0x3101, 0x3001, 0x3A01, 0xD1F9, 0x4770, 0 };

void save_copy(void *to, const void *from, u32 count)
{
    u32 on_stack[4];                          /* the stack is in internal memory */
    const u32 *code = (const u32 *)copy_code;

    on_stack[0] = code[0];
    on_stack[1] = code[1];
    on_stack[2] = code[2];
    on_stack[3] = code[3];
    __asm__ volatile("" ::: "memory");
    ((void (*)(void *, const void *, u32))((u32)on_stack | 1))(to, from, count);
    __asm__ volatile("" ::: "memory");
}

/* ---- the window: 160 x 64 pixels, three sprites with tiles from 768 on, palette 15 ---------------------------------- */

#define PIXELS 0x06016000
#define SPRITE(n, word) R16(0x07000000 + 8 * (n) + 2 * (word))
#define HIDDEN_SPRITES  0x06017B00            /* here the games' own sprites wait */

static void fill_window(u32 eight_pixels)
{
    u32 i;

    for (i = 0; i < WINDOW_WIDTH / 8 * WINDOW_HEIGHT; i++)
        R32(PIXELS + 4 * i) = eight_pixels;
}

void clear_window(void)
{
    fill_window(0x11111111 * BACK);
}

void set_pixel(u32 x, u32 y, u32 colour)
{
    /* two sprites of 64 x 64, then one of 32 x 64 */
    u32 column = x >> 3, row = y >> 3;
    u32 tile = column < 8 ? row * 8 + column : column < 16 ? 64 + row * 8 + column - 8 : 128 + row * 4 + column - 16;
    u32 shift = (x & 3) * 4;
    volatile u16 *at = (volatile u16 *)(PIXELS + tile * 32 + (y & 7) * 4 + ((x & 4) >> 1));

    *at = (*at & ~(15u << shift)) | colour << shift;
}

/* ---- time --------------------------------------------------------------------------------------------------------- */

/* Keeps five slots of music ready.  The producer only works while the mark "the game is computing" is set. */
static void feed_music(void)
{
    if (((R8(0x02000028) - R8(0x02000029)) & 15) < 5) {
        R8(0x02000022) = 1;
        ((void (*)(void))0x086E21B8)();
        R8(0x02000022) = 0;
    }
}

static void wait_for_next_picture(void)
{
    do
        feed_music();
    while (R16(0x04000006) >= 160);
    do
        feed_music();
    while (R16(0x04000006) < 160);
}

/* ---- the window opens --------------------------------------------------------------------------------------------- */

void open_window(u32 game, u32 at_the_start)
{
    static const u16 colours[5] = { 0x2821, 0x7EAB, 0x7FFF, 0x23DF, 0x5EF0 };         /* BACK to DIM */
    struct Window window;
    u32 i, display = R16(0x04000000), bitmap_mode = (display & 7) == 4;

    for (i = 0; i < 5; i++)
        R16(0x050003E2 + 2 * i) = colours[i];
    if (bitmap_mode)
        for (i = 3; i < 128; i++) {
            R16(HIDDEN_SPRITES + 2 * i) = SPRITE(i, 0);
            SPRITE(i, 0) = 0x200;
        }
    clear_window();
    for (i = 0; i < 3; i++) {
        SPRITE(i, 0) = 48 | (i == 2 ? 0x8000 : 0);
        SPRITE(i, 1) = 0xC000 | (40 + 64 * i);
        SPRITE(i, 2) = 0xF000 | (768 + 64 * i);
    }
    R16(0x04000000) = display | 0x1040;

    window_begin(&window, game, at_the_start);
    while (window.page != CLOSED) {
        wait_for_next_picture();
        window_step(&window, ~R16(0x04000130) & K_ALL);
    }

    for (i = 0; i < 3; i++)
        SPRITE(i, 0) = 0x200;
    R16(0x04000000) = display;
    if (bitmap_mode)
        for (i = 3; i < 128; i++) {
            SPRITE(i, 0) = R16(HIDDEN_SPRITES + 2 * i);
            R16(HIDDEN_SPRITES + 2 * i) = 0;
        }
    fill_window(0);
}
