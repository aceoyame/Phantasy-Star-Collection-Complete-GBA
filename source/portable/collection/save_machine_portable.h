/* save_machine_portable.h - adventures/save_machine.h for the portable version: what the save menu of the text adventures needs from the
 * machine.  The rest is in adventures.c. */
#ifndef SAVE_MACHINE_PORTABLE_H
#define SAVE_MACHINE_PORTABLE_H
#include "../m68000/m68k.h"
#include "collection.h"                       /* save_memory */
#include "gba_memory.h"

enum { K_ALL = 0x3FF };

/* ---- the game that is running ---- */

extern int running_game;                      /* 0 to 7 */

#define RUNNING_GAME   ((u32)running_game)
#define STACK_POINTER  m68k.a[7]
#define RAM16(offset)  m68k_ram[((offset) & 0xFFFF) >> 1]
#define GAME_ROM8(address) RB(address)

/* It waits for the next picture in its main loop: only then can the game be changed. */
enum { WAIT_LOOP = 0x3446, STACK_IN_MAIN_LOOP = 0xFFFF6C };
#define GAME_WAITS ((m68k.pc & 0xFFFFFF) == WAIT_LOOP && (STACK_POINTER & 0xFFFFFF) == STACK_IN_MAIN_LOOP)

/* ---- memory for the menu ---- */

extern struct State save_state;
extern u8 save_buffer[256];
extern char room_name[32], short_info[32];

#define SAVE(offset) (save_memory + (offset))
#define STATE        (&save_state)
#endif
