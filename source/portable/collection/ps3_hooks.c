/* ps3_hooks.c - Phantasy Star III: what happens at the places where the collection has changed its program.  See hooks.h. */
#include "../megadrive/megadrive.h"
#include "hooks.h"
#include "ps3.h"

/* in ingame/ */
int ps3_frame(int pressed);
void ps3_enemies(void);
void ps3_ending(void);

enum { START = 0x80 };

/* Once a frame: the game wants to know whether START was pressed, for its pause.  D1 = the buttons. */
static void pause_check(void)
{
    if (!ps3_frame(D1B & START))
        D1B &= ~START;
}

/* The game's own routine puts the number into the memory of the sound processor. */
void ps3_play(int number)
{
    enum { SOUND_QUEUE = 0xD11E, SOUND_WANTED = 0x1C0A };

    G8(SOUND_QUEUE) = number;
    md.z80_ram[SOUND_WANTED] = number;
}

const struct Hook ps3_hooks[] = {
    { PS3_PAUSE, pause_check, WAITS },
    { PS3_ENEMIES, ps3_enemies },
    { PS3_ENDING, ps3_ending },
    { 0, 0 },
};
