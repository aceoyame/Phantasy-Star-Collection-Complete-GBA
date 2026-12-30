/* ps4_page.h - the page of Phantasy Star IV's own tools: a picture of 240 x 160 dots, one byte each, that is built out of sight and then
 * shown at once.
 *
 * In the GBA version the game has routines for it (ARM code, the addresses are the same in both ROM lanes).  The portable version has its
 * own in portable/collection/ps4_page_portable.c. */
#ifndef PS4_PAGE_H
#define PS4_PAGE_H

#include "hw.h"

enum { PAGE_WIDTH = 240, PAGE_HEIGHT = 160 };

/* the dots of windows are 60h + n, n = one of the 16 colours of the game's windows */
enum { TEXT_NORMAL = 0x50, TEXT_DIM = 0x52, TEXT_BRIGHT = 0x53, WINDOW_COLOURS = 0x60606060, WINDOW_INSIDE = 0x6E6E6E6E };

/* buttons */
enum { KEY_UP = 0x01, KEY_DOWN = 0x02, KEY_PAGE_BACK = 0x04, KEY_PAGE_ON = 0x08, KEY_ACCEPT = 0x60, KEY_CANCEL = 0x90, KEY_FIRST_BUTTON = 0x10 };

#ifdef PORTABLE

extern u32 ps4_page_picture[];
void ps4_page_begin(void);
void ps4_page_show(void);
void ps4_page_text(int x, int y, const char *text, int colour);
void ps4_page_cursor(int x, int y);
u32 ps4_page_next_keys(u8 *held);
u32 ps4_page_held_keys(void);
void ps4_page_clear(void);
enum { WORLD_COLOURS = 0x70 };                            /* 16 more, for the map in collection/ps4_world.c */
void ps4_page_world_colour(int number, int gba_colour);

#define PICTURE     ps4_page_picture
#define FRAME_TILES ((const u8 *)MEM(0x088890A9))
#define PAGE_BEGIN  ps4_page_begin
#define PAGE_SHOW   ps4_page_show
#define DRAW_TEXT   ps4_page_text
#define DRAW_CURSOR ps4_page_cursor
#define NEXT_KEYS   ps4_page_next_keys
#define WAIT_FRAME  hw_frame
#define HELD_KEYS   ps4_page_held_keys

#else

typedef void (*PageFn)(void);
typedef void (*TextFn)(int x, int y, const char *text, int colour);
typedef void (*CursorFn)(int x, int y);
typedef u32 (*KeyFn)(u8 *held);
typedef u32 (*HeldFn)(void);

#define PICTURE     ((volatile u32 *)0x0202A000)
#define FRAME_TILES ((const u8 *)0x088890A9)              /* 8 x 8 dots, 4 bits each, 32 bytes per tile, left dot in the high half */
#define PAGE_BEGIN  ((PageFn)0x088532FC)                  /* starts a new picture on top of the field */
#define PAGE_SHOW   ((PageFn)0x088280AC)                  /* copies the picture to the screen */
#define DRAW_TEXT   ((TextFn)0x088533AC)                  /* letters are 8 dots wide */
#define DRAW_CURSOR ((CursorFn)0x08827FEC)
#define NEXT_KEYS   ((KeyFn)0x08853418)                   /* waits a frame, returns the buttons that were newly pressed, plays the sound */
#define WAIT_FRAME  ((PageFn)0x088694E0)
#define HELD_KEYS   ((HeldFn)0x088694E8)

#endif
#endif
