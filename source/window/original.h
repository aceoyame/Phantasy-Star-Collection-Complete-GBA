/*
 * original.h - the data of the original cartridge of Phantasy Star IV, which the GBA version still contains: how to read it, and
 * how to unpack its two packed forms.  Used by story_pictures.c and battle.c.
 */
#ifndef ORIGINAL_H
#define ORIGINAL_H

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed short s16;

enum { SCREEN_W = 240, SCREEN_H = 160 };

/*
 * The cartridge of the original is stored backwards: address a of the original is at 08BA815B - a.  Backwards also turns
 * the order of the bytes round, so that a halfword of the 68000 can be read in one go.
 */
#define ORIGINAL(a) ((const u8 *)(0x08BA815B - (a)))
#define ORIGINAL_HALF(a) ((const u16 *)ORIGINAL((a) + 1))
static inline u32 byte_at(u32 a) { return *ORIGINAL(a); }
static inline u32 half_at(u32 a) { return *ORIGINAL_HALF(a); }
static inline u32 long_at(u32 a) { return half_at(a) << 16 | half_at(a + 2); }

/* A cell of a map, as the 68000 wrote it: number of the tile and */
enum { TILE_NUMBER = 0x7FF, MIRRORED = 0x800, UPSIDE_DOWN = 0x1000 };        /* bits 13 and 14: which line of colours */

/* Unpacks the first `wanted` tiles: eight words for each, the left dot in the lowest 4 bits.  codes: room for 256 numbers. */
void get_tiles(u32 a, u32 wanted, u32 *to, u16 *codes);
/* Unpacks a map of tiles, `most` cells at most; base is added to every cell.  Returns the number of cells. */
u32 get_map(u32 a, u32 base, u16 *to, u32 most);
u32 get_map_slowly(u32 a, u32 base, u16 *to, u32 most); /* the same, with little stack; for small maps */
/* A colour of the original, 0000 BBB0 GGG0 RRR0, as the GBA writes it. */
u16 gba_colour(u32 colour);

/*
 * Fast routines are copied to the stack, which lies in fast memory, and run there.  They must not call anything and must not use
 * constants outside themselves; link.ld checks their length.
 */
#define FAST(name) __attribute__((target("arm"), section(".fast." name), noinline, optimize("O2")))
static inline void copy_code(u32 *to, const u32 *from, int words)
{
    while (words--)
        *to++ = *from++;
}

#endif
