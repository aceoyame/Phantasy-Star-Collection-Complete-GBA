/* ps4_ui.h - lists and messages in the style of Phantasy Star IV's own tool windows, with a description under the list. */
#ifndef PS4_UI_H
#define PS4_UI_H

#include "hw.h"

/* A description line has room for 25 letters.  HELP("text") stops the build if the text is longer. */
#define HELP(text) ((text) + 0 * sizeof(char[sizeof(text) <= 25 + 1 ? 1 : -1]))

/* One row of a list and the two lines that explain it (the second may be 0). */
struct Ps4Row {
    const char *name;
    const char *help1;
    const char *help2;
};

/* Shows a list and waits for a choice.  Returns the row, or -1 if the player cancels. */
int ps4_list(const char *title, const struct Ps4Row *rows, int count, int selected);

/* Shows one or two lines and waits for a button. */
void ps4_say(const char *line1, const char *line2);

/* Parts of a picture that is being built (ps4_page.h): the description window at the bottom, and an empty window.  left and right must be
 * multiples of 8; the window must be at least 16 dots high. */
void ps4_draw_help(const char *line1, const char *line2);
void ps4_window(int left, int top, int right, int bottom);

void ps4_wait_for_release(void);                          /* until no button is held any more; directions do not count */

#endif
