/* plus_ui.h - what New Game Plus looks like in Phantasy Star II and III.  What is carried over is in ps2_plus.c, ps3_plus.c. */
#ifndef PLUS_UI_H
#define PLUS_UI_H

#include "hw.h"

struct SaveLine {
    int slot, level;
    u32 meseta;
};

/* Asks which save the party comes from.  Returns its slot, or -1. */
int plus_choose_save(const struct SaveLine *saves, int count);

/* Offers New Game Plus in a new game.  take_over asks for the save and returns 1 if one was taken over. */
void plus_offer(int game, int (*take_over)(void));

#endif
