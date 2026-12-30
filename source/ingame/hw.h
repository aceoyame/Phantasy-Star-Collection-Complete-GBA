/* hw.h - the few things the in-game menus need from the machine.  Everything else is plain C.  With PORTABLE defined, the same
 * names come from portable/collection/gba_memory.h, and the menus run in the portable version. */
#ifndef HW_H
#define HW_H

#ifdef PORTABLE
#include "gba_memory.h"
#else

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed char s8;
typedef short s16;
typedef int s32;

/* memory of the GBA by its address */
#define R8(address)   (*(volatile u8 *)(address))
#define R16(address)  (*(volatile u16 *)(address))
#define R32(address)  (*(volatile u32 *)(address))
#define MEM(address)  ((u8 *)(address))                   /* a place in memory used as an array */
#define SAVE8(offset) R8(0x0E000000u + (offset))          /* the save memory of the cartridge, 32 KB, only byte by byte */

/* Work RAM of the 68000 in PSII and PSIII by its address there (FF0000-FFFFFF; only the last four digits count).  The games
 * keep it upside down, so that an aligned 16 bit number can be read in one go. */
#define G8(address)   R8(0x0200FFFFu - ((address) & 0xFFFFu))
#define G16(address)  R16(0x0200FFFEu - ((address) & 0xFFFFu))

/* Work RAM in PSIV: FF0000 to FFFFFF is at 02000000, high byte first. */
#define P4RAM(address) R8(0x02000000u + ((address) & 0xFFFFu))

/* PSII and PSIII keep the registers of the original processor here, D0 first. */
#define REGISTER_D0   R32(0x03004000)

/* a number that nobody can foresee: the line of the picture */
#define RANDOM_LINE   R16(0x04000006)

/* buttons */
enum {
    K_A = 1,
    K_B = 2,
    K_SELECT = 4,
    K_START = 8,
    K_RIGHT = 16,
    K_LEFT = 32,
    K_UP = 64,
    K_DOWN = 128,
    K_R = 256,
    K_L = 512,
    K_DIRECTIONS = K_RIGHT | K_LEFT | K_UP | K_DOWN,
    K_CLOSE = K_A | K_B | K_START
};

static inline u32 hw_keys(void)
{
    return ~R16(0x04000130) & 1023u;
}

/* Sleeps until the next picture.  The interrupt of the game goes on and keeps the music running. */
static inline void hw_frame(void)
{
    __asm__ volatile("swi 5" ::: "r0", "r1", "r2", "r3", "memory");
}

#endif
#endif
