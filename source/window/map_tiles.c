/*
 * map_tiles.c - the pictures of the map are still there after a fight.
 *
 * The game keeps the tiles of the map at 02010000 while a fight goes on, and does not load them again afterwards.  But some enemies
 * unpack the picture of their attack to 02011000 (088F7A30), over a part of them.  While walking, nothing was to be seen of that,
 * because the finished picture is only moved; but as soon as a window opened, the whole picture was put together again, with strange
 * dots in it.  So after a fight we look whether the tiles have changed, and if so, unpack them again.  Both lanes need this.
 */
#include "original.h"

#define TILES ((u8 *)0x02010000)                        /* 2048 tiles as in the picture memory of the original */
#define FIELD_MAP (*(const volatile u8 *)0x0200EC28 << 8 | *(const volatile u8 *)0x0200EC29)
#define WAIT_FRAME ((void (*)(void))0x088694E0)         /* and the sound goes on */
#define UNPACK ((u32 (*)(u32, u8 *, u32))0x0880D4EC)    /* address in the original, where to, room */
enum { MAPS = 0x100000, NUMBER_OF_MAPS = 417 };         /* a table of addresses */
enum { WATCHED = 0x5000, TILE = 32, ALL_TILES = 0x10000, NO_MORE = 0xFFFF };

static u32 sum_of_tiles(void)
{
    u32 sum = 0;
    for (const u32 *word = (const u32 *)TILES, *end = (const u32 *)(TILES + WATCHED); word < end; word += 4)
        sum = (sum << 1 | sum >> 31) + word[0] + 3 * word[1] + 5 * word[2] + 7 * word[3];
    return sum;
}

/* What a map begins with: two bytes, then for each packed group of tiles the number of its first tile and its address. */
static void unpack_tiles_of_map(void)
{
    u32 at = long_at(MAPS + 4 * FIELD_MAP) + 2;
    for (u32 first; (first = half_at(at)) != NO_MORE; at += 6)
        if (first * TILE < WATCHED)
            UNPACK(long_at(at + 2), TILES + first * TILE, ALL_TILES - first * TILE);
}

/* A fight begins in white, as in the original: the map becomes brighter for 13 frames, the screen stays white until the battlefield is
 * there, and that comes out of the white (08C800DC, if no layer is shown then).  The GBA version did only the last of this, after a
 * black screen, and nothing at all for a fight that begins in a menu.
 * "Everything brighter" stays on while the game loads the fight, because the colours change on the way. */
#define DISPLAY     (*(volatile u16 *)0x04000000)
#define EFFECT      (*(volatile u16 *)0x04000050)
#define BRIGHTNESS  (*(volatile u16 *)0x04000054)
#define EACH_LINE   (*(volatile u32 *)0x040000B8)       /* what changes from line to line on some maps (DMA 0) */

static void become_white(void)
{
    enum { STEPS = 13, BRIGHTEST = 16, EVERYTHING_BRIGHTER = 0xBF };

    for (u32 step = 1; step <= STEPS; step++) {
        WAIT_FRAME();
        EFFECT = EVERYTHING_BRIGHTER;
        BRIGHTNESS = step * BRIGHTEST / STEPS;
    }
    EACH_LINE = 0;
    DISPLAY = 0;
}

u32 fight_and_keep_map(u32 (*fight)(u32), u32 argument)
{
    u32 display = DISPLAY, effect = EFFECT, before = sum_of_tiles();

    become_white();
    u32 result = fight(argument);
    if (!result && !DISPLAY) {                          /* there was none */
        DISPLAY = display;
        EFFECT = effect;
        BRIGHTNESS = 0;                                 /* nobody can read it; the map never uses it */
    }
    if (sum_of_tiles() != before && FIELD_MAP < NUMBER_OF_MAPS)
        unpack_tiles_of_map();
    return result;
}

#ifndef FULL_SIZE_BATTLES                               /* otherwise battle.c has these two */
u32 random_fight(u32 argument) { return fight_and_keep_map((u32 (*)(u32))0x08C80300, argument); }
u32 event_fight(u32 argument) { return fight_and_keep_map((u32 (*)(u32))0x08C7D568, argument); }
#endif
