/* ds_memory.h - comes before every file of the collection that is compiled for the second processor of a DS (Makefile).
 * The work memory of the games lies at the same addresses as on a GBA.  The save memory does not: ls_save is a copy of its first
 * 2 KB, where the dungeon map is kept. */
#pragma once
#include "hw.h"

extern u8 ls_save[2048];
#undef SAVE8
#define SAVE8(offset) (ls_save[offset])
