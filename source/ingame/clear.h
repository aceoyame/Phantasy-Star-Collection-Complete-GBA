/* clear.h - which games have been finished once.  The note opens New Game Plus, and in a production build the debug menus. */
#ifndef CLEAR_H
#define CLEAR_H

enum {
    CLR_PS1 = 1,
    CLR_PS2 = 2,
    CLR_PS3 = 4,
    CLR_PS4 = 8,
    CLR_GAIDEN = 16,
    CLR_ADV = 32
};

int clear_get(void);                                      /* the bits of all finished games */
void clear_set(int bit);

#endif
