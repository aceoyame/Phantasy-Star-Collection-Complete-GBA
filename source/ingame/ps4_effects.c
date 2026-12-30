/* ps4_effects.c - Phantasy Star IV on the GBA: hides the speckled tiles that a few frames of GIZAN, REVER and Paladin Blow
 * carried along (the drawings run on into data that is not a drawing).
 *
 * The tiles are emptied in sprite memory, after the game has copied a frame there.  The cartridge keeps its bytes: the game
 * reads them for other things, and clearing them there broke other moves.  GBA only; hooks_ps4.s calls in from the two
 * places that copy those frames (install.py connects them). */
#include "ps4.h"

#define SPRITE_MEMORY 0x06010000u

static const u32 NOISE[][2] = {      /* from, up to (cartridge addresses, whole tiles) */
    {0x0936317C, 0x09365F7C},
    {0x093B7574, 0x093B7F14},
    {0x093B9D74, 0x093BBF94},
    {0x093BCEF4, 0x093BCF34},
    {0x093D72F4, 0x093D7774},
    {0x0944A2C0, 0x0944A7E0}
};

/* "tiles" tiles of the cartridge at "source" now stand in sprite memory from tile "first". */
static void ps4_hide_noise(u32 source, u32 first, u32 tiles)
{
    for (unsigned run = 0; run < sizeof NOISE / sizeof NOISE[0]; run++) {
        if (source + tiles * 32 <= NOISE[run][0] || source >= NOISE[run][1])
            continue;
        for (u32 tile = 0; tile < tiles; tile++) {
            u32 at = source + tile * 32;

            if (at >= NOISE[run][0] && at < NOISE[run][1]) {
                volatile u32 *to = (volatile u32 *)(SPRITE_MEMORY + (first + tile) * 32);

                for (int word = 0; word < 8; word++)
                    to[word] = 0;
            }
        }
    }
}

/* 087F9930, the end of the plain copy 087F9908, which the newer code uses for all its drawings. */
void ps4_hide_copied(u32 source, u32 destination, u32 bytes)
{
    enum { COLOURS = 0x02023400, MAGENTA = 0x7C1F };

    /* The colours of a fight: number 0 is magenta, "nothing".  BLACK WAVE shows it over the whole screen, a shaking picture in one line. */
    if (destination == COLOURS && *(volatile u16 *)destination == MAGENTA)
        *(volatile u16 *)destination = 0;
    if (destination >= SPRITE_MEMORY && destination < SPRITE_MEMORY + 0x8000u)
        ps4_hide_noise(source, (destination - SPRITE_MEMORY) / 32, (bytes + 31) / 32);
}

/* 0904DBE0: GIZAN's frames, and others, go through another copy of the game, 0904EB70. */
void ps4_copy_effect(u32 source, u32 destination, u32 bytes)
{
    ((void (*)(u32, u32, u32))0x0904EB70u)(source, destination, bytes);
    ps4_hide_copied(source, destination, bytes);
}
