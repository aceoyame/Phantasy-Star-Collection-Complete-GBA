/* adventures.h - the eight text adventures of Phantasy Star II, which were written for the Mega Drive. */
#ifndef ADVENTURES_H
#define ADVENTURES_H
#include <stdint.h>
#include "game.h"
#include "originals.h"

/* Older generated headers had every adventure enabled. */
#ifndef PSC_TA_MASK
#define PSC_TA_MASK 0xff
#endif
#define TA_AVAILABLE(number) ((PSC_TA_MASK & (1u << (number))) != 0)

enum AdventureNumber { ANNE, RUDGER, KINDS, SHILKA, AMIA, HUEY, EUSIS, NEI, ADVENTURES };

struct M68kProgram;
struct Z80Program;
extern const struct M68kProgram *const adventure_programs[ADVENTURES];
extern const struct Z80Program adventure_driver_program;              /* the sound program, the same for all */

enum { ADVENTURE_SIZE = 0x40000, ADVENTURE_PIECE_SIZE = 0x1000,
       ADVENTURE_ROM_BASE = 0x08000000, ADVENTURE_DIR_OFFSET = 0x5414, ADVENTURE_DIR_ENTRY = 16 };            /* bytes */

/* Puts a cartridge image together from the collection's ROM, as 16 bit words of this computer. */
void adventure_image(enum AdventureNumber number, uint16_t *words);

/* for games.c, see game.h */
void adventure_start(int number);
int adventure_run_frame(unsigned buttons, uint32_t *picture, int16_t *sound);
int adventure_visit_state(Visit *visit);
#endif
