/* save_menu.h - the save menu of the text adventures: its window, and what the menu and the machine want from each other.
 *
 *     save_menu.c                  the menu
 *     save_records.h               what a save contains
 *     save_machine.h, .c           everything that depends on the GBA
 *     portable/collection/save_machine_portable.h, adventures.c        the same for the portable version */
#ifndef SAVE_MENU_H
#define SAVE_MENU_H
#include "save_machine.h"

struct State {
    u8 rounds_shown;                          /* how long HOW TO PLAY has been on screen */
    u8 last_keys;
    u8 press_start;                           /* so many rounds long the game sees START pressed */
    u8 load_again;
};

/* ---- the window ---- */

enum { WINDOW_WIDTH = 160, WINDOW_HEIGHT = 64, ROWS = 5 };
enum { BACK = 1, FRAME, WHITE, YELLOW, DIM };             /* its colours; 0 is transparent */

enum Page {
    CLOSED,
    WAIT_FOR_RELEASE,                         /* the game must not see the button that closed the window */
    AT_THE_START, DAMAGED_AT_THE_START, IN_THE_GAME,      /* the main pages */
    ASK_REPLACE, ASK_LOAD, ASK_DELETE,
    MESSAGE
};

struct Window {
    u8 game;                                  /* 0 to 7, in the order of games[] */
    u8 at_the_start;                          /* it is there to offer CONTINUE */
    u8 save;                                  /* NO_SAVE, SAVE_OK or SAVE_DAMAGED */
    u8 page, closes;                          /* closes: after this message */
    u8 first, count, chosen;                  /* the rows from `first` on can be chosen */
    u16 keys;                                 /* held at the last step */
    const char *rows[ROWS];
};

void window_begin(struct Window *w, u32 game, u32 at_the_start);
void window_step(struct Window *w, u32 keys);             /* once per picture with the held buttons, until w->page is CLOSED */

/* Called once per round of the game.  keys: the held buttons.  Returns the buttons that the game shall see. */
u32 menu_input(u32 keys);

/* ---- what the machine does for the menu ---- */

/* The game stands still, the music goes on, and window_step() is called until the window is closed.  On the GBA all that happens
 * before open_window() returns, in the portable version later. */
void open_window(u32 game, u32 at_the_start);
void clear_window(void);                      /* fills it with BACK */
void set_pixel(u32 x, u32 y, u32 colour);     /* in the window */
void save_copy(void *to, const void *from, u32 count);    /* to or from the save memory */
#endif
