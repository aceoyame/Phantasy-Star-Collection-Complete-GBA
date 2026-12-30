/* battle_dots.h - from four bits per dot to eight, four dots at a time.  Included by the fast routines, which must not call anything. */
#ifndef BATTLE_DOTS_H
#define BATTLE_DOTS_H

#define INLINE static inline __attribute__((always_inline))

INLINE u32 swap_bytes(u32 v)
{
    v = (v >> 8 & 0x00FF00FF) | (v & 0x00FF00FF) << 8;
    return v >> 16 | v << 16;
}

/*
 * Four dots from two bytes of a tile.  The 68000 wrote two dots into each byte, the left one into the upper half; on the page
 * every dot is a byte, and the left one stands in the lowest byte of a word.  First the two bytes are pulled apart, the one that
 * is further left into bits 0-7 and the other one into bits 16-23, then the halves of both.
 */
INLINE u32 low_byte_first(u32 half)  { return (half | half << 8) & 0x00FF00FF; }
INLINE u32 high_byte_first(u32 half) { return (half >> 8 | half << 16) & 0x00FF00FF; }
INLINE u32 four_dots(u32 bytes)      { return (bytes >> 4 & 0x000F000F) | (bytes & 0x000F000F) << 8; }
INLINE u32 four_mirrored_dots(u32 bytes) { return (bytes & 0x000F000F) | (bytes << 4 & 0x0F000F00); }

/* Four dots over what lies under them; colour 0 lets it show through.  colours: first colour of the line, four times.
 * keep: 0 paints them all in one colour. */
INLINE u32 over(const u32 *under, u32 dots, u32 colours, u32 keep)
{
    const u32 all = 0x10101010;
    u32 solid = (dots + 0x0F0F0F0F) & all, mask, below;

    dots = (dots & keep) | colours;
    if (solid == all)
        return dots;
    mask = solid - (solid >> 4);
    mask |= mask << 4;
    below = *under;
    return below ^ ((below ^ dots) & mask);
}

#endif
