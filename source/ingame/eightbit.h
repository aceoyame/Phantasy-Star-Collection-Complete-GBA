/* eightbit.h - Phantasy Star I and Phantasy Star Gaiden: how C code reaches the memory of these games.
 *
 * Both are programs for the Z80.  When the Z80 code writes a number from 60h to 7Eh to the bank register FFFFh, hooks_8bit.s calls
 * ps1_call() or gaiden_call() with it.  Parameters and results are left in the game's own work RAM. */
#ifndef EIGHTBIT_H
#define EIGHTBIT_H

#include "hw.h"

/* work RAM of the Z80, C000 to DFFF */
#define Z8(address) R8(0x02015ADCu + (address) - 0xC000u)

static inline int z16(u32 address)
{
    return Z8(address) | Z8(address + 1) << 8;
}

static inline void set_z16(u32 address, int value)
{
    Z8(address) = value;
    Z8(address + 1) = value >> 8;
}

#endif
