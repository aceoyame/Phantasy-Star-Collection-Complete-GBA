/* option_effects.h - what ps2_options.c and ps3_options.c share.
 *
 * The GBA version carries the options out with changes in its machine code (source/repairs/).  Here most of them are changes in the copy of
 * the cartridge that the original program reads, and the others are functions at places of the program, see hooks.h. */
#ifndef OPTION_EFFECTS_H
#define OPTION_EFFECTS_H
#include <stdint.h>
#include "options.h"

int option_value(int game, int which);        /* one value of a game's record, see options.h */

/* Puts a byte into the copy of the cartridge, or the original one back. */
void cartridge_byte(uint32_t place, int is_changed, int byte);
void correct_checksum(void);                  /* after such changes */

/* Has the record of this game changed since the last call that said 1?  Also 1 after a start and after a stored state was restored. */
int options_are_new(const uint8_t *record);
void options_must_be_carried_out(void);
#endif
