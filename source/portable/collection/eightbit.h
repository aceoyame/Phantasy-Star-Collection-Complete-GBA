/* eightbit.h - the three games of the collection that were written for the Master System and the Game Gear.
 *
 * Their programs are translated from Z80 code (z80/translate.py); this is the machine around them: the console, the save memory
 * of the collection, and the menus in C that Phantasy Star I and Gaiden call through their bank register (source/ingame/). */
#ifndef EIGHTBIT_H_PORTABLE
#define EIGHTBIT_H_PORTABLE
#include "../mastersystem/mastersystem.h"
#include "collection.h"
#include "game.h"

enum EightBitNumber { PHANTASY_STAR_1, ADVENTURE, GAIDEN, EIGHTBIT_GAMES };

struct EightBitGame {
    uint32_t place, size;                     /* the cartridge image inside the ROM of the collection */
    uint8_t is_gamegear, has_fm;
    uint32_t saves, saves_size;               /* the part of the collection's save memory that is the cartridge RAM */
    const struct Z80Program *program;
};
extern const struct EightBitGame eightbit_games[EIGHTBIT_GAMES];

struct EightBitMachine {
    struct MasterSystem console;
    uint8_t page[0x4000];                     /* Gaiden: the page of text that the menus write */
    enum EightBitNumber number;
    uint8_t *save;                            /* the save memory of the collection; a part of it is the RAM on the cartridge */
};

void machine_reset(struct EightBitMachine *m, enum EightBitNumber number, uint8_t *save);
void machine_set_buttons(struct EightBitMachine *m, unsigned buttons);        /* of the GBA, see gba_memory.h */

const uint8_t *machine_page(const struct EightBitMachine *m, int page);       /* 8 KB, for reading */
int machine_write(struct EightBitMachine *m, unsigned address, uint8_t value);        /* 1: the pages have changed */

/* Support older cartridges without the transfer mailbox. */
static inline void machine_gaiden_transfer(struct EightBitMachine *m, uint8_t service, uint16_t de, uint16_t hl)
{
    if (service == 0x6B || service == 0x6C) {
        uint16_t end = service == 0x6B ? de : hl;
        m->console.ram[0x1FF6] = end & 255;
        m->console.ram[0x1FF7] = end >> 8;
    }
}

/* The memory that a menu of I or Gaiden names by its GBA address; 0: none of them runs now, or the address is another one. */
uint8_t *eightbit_memory(uint32_t address);

/* The machine that runs the translated programs. */
extern struct EightBitMachine eightbit;
void eightbit_look(void (*look)(void));                                       /* runs this as if its game had called a menu */

/* for games.c, see game.h */
void eightbit_start(int number);
int eightbit_run_frame(unsigned buttons, uint32_t *picture, int16_t *sound);
int eightbit_visit_state(Visit *visit);
void eightbit_state_restored(void);
#endif
