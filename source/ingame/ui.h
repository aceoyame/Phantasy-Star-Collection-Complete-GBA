/* ui.h - windows, lists and text inside Phantasy Star II and III.
 *
 * Everything is drawn with the tiles that the running game has loaded for its own windows, on the layer it uses for them.
 * Columns and rows count letters of 8 x 8 dots from the upper left corner; the screen has 30 columns and 20 rows. */
#ifndef UI_H
#define UI_H

#include "hw.h"

#define ui_game (*(int *)MEM(0x0203D3F0))                 /* 2 = Phantasy Star II, 3 = Phantasy Star III */

/* One row of a list with two lines that explain it (the second may be 0). */
struct UiRow {
    const char *name;
    const char *help1;
    const char *help2;
};

/* A description line has room for 27 letters.  UI_HELP("text") stops the build if the text is longer. */
#define UI_HELP(text) ((text) + 0 * sizeof(char[sizeof(text) <= 27 + 1 ? 1 : -1]))

/* opening and closing: the covered part of the picture is kept and comes back */
void ui_open(int game);
void ui_close(void);
void ui_restore(int column, int row, int width, int height);

/* drawing; single cells: ui_layer.h */
void ui_window(int column, int row, int width, int height);
void ui_clear(int column, int row, int width, int height);
void ui_text(int column, int row, const char *text);
void ui_text_right(int last_column, int row, const char *text);
void ui_cursor(int column, int row, int on);
void ui_help(const char *line1, const char *line2);       /* the window for two lines at the bottom */

/* waiting for the player */
u32 ui_next_key(void);                                    /* the next button that is pressed; directions repeat */
void ui_say(const char *line1, const char *line2);        /* shows two lines until a button is pressed */
int ui_ask(const char *line1, const char *line2);         /* No or Yes; returns 1 for Yes */

/* Lists.  They return the chosen row or -1 if the player cancels. */
int ui_list(int column, int row, int width, const char *const *names, int count, int selected);
int ui_menu(int column, int row, int width, const struct UiRow *rows, int count, int selected);
/* A long list in a window with few rows; left, right, L and R turn pages.  write_line(i, text) writes row i. */
int ui_pick(int column, int row, int width, int visible, int count, int selected, void (*write_line)(int, char *));

/* What the menus remember while the game runs: the row that was chosen last in some long lists, and so on. */
struct Remembered {
    int place, thing, enemy;
    u32 dice;                                             /* the last random number */
    u8 small_talk;                                        /* how often Nei had nothing special to say */
};
extern struct Remembered remembered;

/* number of a sound of Phantasy Star II; 0 = the sound of its cursor.  III stays silent. */
void ui_beep(int sound);

/* writing numbers and text into a buffer; they return the new end */
char *fmt_str(char *out, const char *text);
char *fmt_dec(char *out, u32 value, int width);           /* filled up with blanks on the left */
char *fmt_hex(char *out, u32 value, int digits);

#endif
