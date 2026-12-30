#pragma once
/* Translator.h - runs the code of a 32 MB cartridge that lies everywhere in it.
 *
 * A GBA runs its code out of the cartridge.  On a DS the cartridge is a file on a card, and pieces of it come and go in memory.  So the
 * first time a piece of code is needed, it is translated: ARM code nearly word by word, Thumb code into the same instructions in ARM
 * form.  Whatever depends on the place of the code (branches, constants beside the code, the program counter) gets its value then.
 * Afterwards it runs directly on the processor.
 *
 * A place in the cartridge is written as 08xxxxxx, plus 1 for Thumb.  Return addresses in the registers and on the stack of the game
 * are places in the translated code; every other address of code is one of the cartridge, and leads to tr_find() by a prefetch abort. */

#define TR_AREA         0x02100000
#define TR_AREA_SIZE    0x00080000              /* 512 KB; a game needs 100 to 350 */

/* An undefined instruction with a condition and a number of 16 bits: something for tr_trap(). */
#define TR_TRAP         0x07F000F0

#ifndef __ASSEMBLER__
#ifdef __cplusplus
extern "C" {
#endif

struct TrCounts { u32 blocks, words, traps, finds, flushes, trap_calls; };
extern struct TrCounts tr_counts;
extern u32 tr_unknown[4];

void tr_init(void);
u32 tr_find(u32 place, u32 *registers);         /* where the translated code is */
u32 tr_trap(u32 instruction, u32 site, u32 *registers, u32 cpsr);            /* where to go on; + 1: in Thumb state */

#ifdef __cplusplus
}
#endif
#endif
