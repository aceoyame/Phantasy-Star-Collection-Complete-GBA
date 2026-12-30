/* battle.c - a fight from its beginning to its end: memory and fast code.  battle.h explains the picture. */
#include "battle.h"

int is_wide(u32 kind)
{
    return kind - DARK_FORCE < 6 || kind - ZIO < 2 || kind == ZIO_IN_THE_STORY;
}

u32 wide_kind(void)
{
    return ENEMY_KNOWN[0] && is_wide(ENEMY_KIND[0]) ? ENEMY_KIND[0] : 0;
}

struct Box clip(void)
{
    if (CLIPPED)
        return (struct Box){CLIP_X0 < 0 ? 0 : CLIP_X0, CLIP_Y0 < 0 ? 0 : CLIP_Y0, CLIP_X1 > SCREEN_W ? SCREEN_W : CLIP_X1,
                            CLIP_Y1 > SCREEN_H ? SCREEN_H : CLIP_Y1};
    return (struct Box){0, 0, SCREEN_W, SCREEN_H};
}

void set_clip(struct Box box)
{
    CLIP_X0 = box.x0;
    CLIP_Y0 = box.y0;
    CLIP_X1 = box.x1;
    CLIP_Y1 = box.y1;
    CLIPPED = 1;
}

/* ---- a whole fight ---- */

enum { FAST_ROOM_WORDS = 444 };
#define LENDER ((const u32 *)0x09EEF360)                /* the field's routine: what normally stands in FAST_ROOM */
__attribute__((target("arm"), naked, section(".fast.fight.first"))) void not_in_a_fight(void)
{
    __asm__("bx lr");                                   /* if the game calls the field's routine during a fight */
}

void prepare_fast_room(void)
{
    if (wide_kind())
        copy_code((u32 *)FAST_ROOM + (other_code - fight_code), wide_code, wide_code_end - wide_code);
}

#ifdef MIXED_BATTLES
/* ---- whose fight is it? ---- */

int is_ours(u32 kind)
{
    static const u32 ours[5] = {OUR_KINDS};             /* a bit for each kind of enemy, from battle_choice.py */
    return kind < KINDS && ours[kind / 32] >> kind % 32 & 1;
}

/* The game wants the first picture of a fight: now it knows the enemies. */
void choose_renderer(void)
{
    if (WHOSE_FIGHT != UNDECIDED_FIGHT)
        return;
    WHOSE_FIGHT = GAMES_FIGHT;
    for (u32 place = 0; place < ENEMY_COUNT && place < PLACES; place++)
        if (is_ours(ENEMY_RECORD(place)[KIND]))
            WHOSE_FIGHT = OUR_FIGHT;
    if (FIGHT_IS_OURS)
        copy_code((u32 *)FAST_ROOM, fight_code, other_code_end - fight_code);
}
#endif

#ifdef IGGLANOVA_TOO
/*
 * The first story fight, in Piata's basement, and its like in Zema: Igglanova between two places for her Xanafalgues.  The GBA version shows
 * these three as finished small sprites, and everywhere asks EVENT_FIGHT == 0 for it; so in Stage26 she still has the size of the older
 * releases.  Here EVENT_FIGHT gets a number that means nothing, and the fight is drawn like all others.  Two things have to be remembered:
 * the battlefield, which the game finds by that number (battle_igglanova.s), and that it is this fight, for the rules of calling back a
 * Xanafalgue (igglanova.py lets them read NOT_IGGLANOVAS_FIGHT).
 */
#define EVENT_FIGHT          (*(volatile u8 *)0x02028D04)
#define NOT_IGGLANOVAS_FIGHT (*(volatile u8 *)0x0203ABF8)
#define FIGHT_NUMBER         (*(volatile u32 *)0x0203ABF4)
enum { SOME_EVENT = 0x40, NUMBER_IS_THERE = 0x5E000000 };

/* The game wants the first picture of a fight, on this battlefield. */
void igglanova_like_others(u32 battlefield)
{
    if (EVENT_FIGHT)
        return;
    EVENT_FIGHT = SOME_EVENT;
    NOT_IGGLANOVAS_FIGHT = 0;
    FIGHT_NUMBER = NUMBER_IS_THERE | battlefield;
}
#endif

/* During a fight the fast room holds our routines; outside it holds the field's, which begins otherwise. */
int in_a_fight(void) { return FIGHT_IS_OURS && *(const u32 *)FAST_ROOM == *(const u32 *)fight_code; }

static u32 fight(u32 routine, u32 argument)
{
#ifdef MIXED_BATTLES
    WHOSE_FIGHT = UNDECIDED_FIGHT;
#else
    copy_code((u32 *)FAST_ROOM, fight_code, other_code_end - fight_code);
#endif
    FIGHT->background = FIGHT->waves = FIGHT->white = FIGHT->party_is_away = FIGHT->face = FIGHT->party_comes_later = 0;
    FIGHT->red = FIGHT->nothing_is_left = FIGHT->beam_time = FIGHT->destruct = FIGHT->black_wave = FIGHT->casting = FIGHT->current_combo = 0;
    FIGHT->step = FIGHT->time = FIGHT->wave_time = FIGHT->status = 0;
#ifdef IGGLANOVA_TOO
    NOT_IGGLANOVAS_FIGHT = 0xFF;
    FIGHT_NUMBER = 0;
#endif
    u32 result = fight_and_keep_map((u32 (*)(u32))routine, argument);
#ifdef IGGLANOVA_TOO
    FIGHT_NUMBER = 0;
#endif
    stop_waves();
#ifdef MIXED_BATTLES
    int ours = FIGHT_IS_OURS;
    WHOSE_FIGHT = 0;
    if (!ours)
        return result;
#endif
    copy_code((u32 *)FAST_ROOM, LENDER, FAST_ROOM_WORDS);
    return result;
}

/* The game calls these two instead of its own routines. */
u32 random_fight(u32 argument) { return fight(0x08C80300, argument); }
u32 event_fight(u32 argument) { return fight(0x08C7D568, argument); }

/* battle.s reads these two. */
_Static_assert(__builtin_offsetof(struct FightMemory, background) == 0, "battle.s: glow_entry");
_Static_assert(__builtin_offsetof(struct FightMemory, flashing) == 8, "battle.s: glow_entry");
_Static_assert(__builtin_offsetof(struct FightMemory, handler) == 28, "battle.s: wave_interrupt");
_Static_assert(PLACES * DRAWN_SIZE >= 3 + MOST_CELLS_OF_A_WIDE_ONE, "a wide enemy needs more room");

/*
 * For a few enemy moves the game pastes pictures that were made for the small screen.  Over our full-size battle they are
 * rubbish, so Stage26 calls these instead.  Earthquake: King Rappy lies down (sprites); take the standing one off the screen.
 * The game copies the whole page again when the move ends.
 */
void paste_nothing(const u8 *from, u8 *to, u32 bytes) { (void)from; (void)to; (void)bytes; }

void hide_standing_enemy(const u8 *from, u8 *to, u32 bytes)
{
    (void)from; (void)bytes;
    if (to != (u8 *)0x06001C74)                         /* once in each frame: at the first line of the paste */
        return;
    for (u32 line = 0; line < PARTY_TOP; line++) {      /* down to the party */
        const u32 *under = BACKGROUND_LINE(line);
        u32 *screen = (u32 *)0x06000000 + line * (SCREEN_W / 4);
        for (u32 word = 19; word < 44; word++)
            screen[word] = under[word];
    }
}
