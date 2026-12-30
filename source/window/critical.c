/*
 * critical.c - a critical hit in a fight that the GBA version draws: the battlefield flashes white three times, as in the original.
 *
 * The game's routine for the frames after a hit (08844854) still counts these flashes, but it was made to write the battlefield's own
 * colours in place of the white, because the small battlefields share their colours with the windows and the party.  So the whole
 * picture of the background becomes brighter instead, and the second window of the display keeps that away from the party's status.
 * Our own fights do it with colours: battle_enemies.c, hit_tick().
 */
#include "original.h"
#ifdef MIXED_BATTLES
#include "battle.h"
#endif

typedef void (*HitTick)(const u8 *enemies, u32 all, u32 target, u32 time, const u16 *colours);
#define OLD_HIT_TICK ((HitTick)0x08844854)
#define HIT          (*(const volatile u8 *)0x0202914A) /* bits 0-3: who is hit; 4-7: and it is critical */
#define ENEMIES      (*(const volatile u32 *)0x02024000)
#define IO(offset)   (*(volatile u16 *)(0x04000000 + (offset)))
enum { DISPLAY = 0, WINDOW_X = 0x42, WINDOW_Y = 0x46, IN_WINDOWS = 0x48, EFFECT = 0x50, BRIGHTNESS = 0x54 };
enum { SECOND_WINDOW = 0x4000, NO_EFFECT_INSIDE = 0x1F0F, EFFECT_INSIDE = 0x002F, BRIGHTER = 0xA4 };
enum { STATUS_X = 12 << 8 | 228, STATUS_Y = 126 << 8 | 160 };
enum { RECORD = 62, KIND_OF_ENEMY = 20, NO_FLASH = 0xC0B6, FIRST = 17, NEXT = 8, FRAMES = 14 };

static int flashes(u32 kind)
{
    u32 entry;

    for (u32 at = NO_FLASH; (entry = byte_at(at)) != 0; at++)
        if (entry == kind)
            return 0;
    return 1;
}

/* As the game counts: seven of fourteen frames, for each enemy that is hit eight frames after the one before. */
static int is_white(const u8 *enemies, u32 all, u32 target, u32 time)
{
    u32 start = FIRST;

    for (u32 place = 0; place < ENEMIES && place < 4; place++, enemies += RECORD) {
        if (!*(const u16 *)enemies || !(all || place == target))
            continue;
        u32 since = time - start;
        start += NEXT;
        if ((HIT >> place & 0x11) == 0x11 && since && since < FRAMES && (FRAMES - since) & 2 && flashes(enemies[KIND_OF_ENEMY]))
            return 1;
    }
    return 0;
}

void hit_with_flash(const u8 *enemies, u32 all, u32 target, u32 time, const u16 *colours)
{
    OLD_HIT_TICK(enemies, all, target, time, colours);
#ifdef MIXED_BATTLES
    if (FIGHT_IS_OURS)
        return;
#endif
    int white = is_white(enemies, all, target, time);

    if (white && !IO(EFFECT)) {
        IO(WINDOW_X) = STATUS_X;
        IO(WINDOW_Y) = STATUS_Y;
        IO(IN_WINDOWS) = NO_EFFECT_INSIDE;
        IO(DISPLAY) |= SECOND_WINDOW;
        IO(BRIGHTNESS) = 16;
        IO(EFFECT) = BRIGHTER;
    } else if (!white && IO(EFFECT) == BRIGHTER) {
        IO(EFFECT) = IO(BRIGHTNESS) = 0;
        IO(DISPLAY) &= ~SECOND_WINDOW;
        IO(IN_WINDOWS) = EFFECT_INSIDE;
        IO(WINDOW_X) = IO(WINDOW_Y) = 0;
    }
}
