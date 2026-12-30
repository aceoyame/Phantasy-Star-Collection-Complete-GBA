/*
 * battle_status.c - the window with the names, hit points and technique points of the party.
 *
 * The game wants it with every new picture, that is with every step in a menu, and drawing its letters takes longer than a frame.  But
 * it seldom changes.  Therefore the lowest lines of the page stay as they are while nobody has painted over them, and the game's
 * routine is only called if one of the records that it reads is different from the last time.
 */
#include "battle.h"

enum { RECORD_SIZE = 62, MEMBERS = 5 };
#define LINES_OF_WINDOW ((const u32 *)(PAGE + PARTY_END * SCREEN_W))
enum { WORDS_OF_WINDOW = (SCREEN_H - PARTY_END) * SCREEN_W / 4 };
u32 sum_of_words(const u32 *from, u32 words);           /* battle.s; words: a multiple of 4 */
void old_status_window(const u8 *party, u32 members, u32 actor);        /* battle.s */

/* A new picture begins.  Returns 1 if the lowest lines of the page can stay. */
int status_window_stays(void)
{
    FIGHT->status_stays = FIGHT->status && FIGHT->status_dots == sum_of_words(LINES_OF_WINDOW, WORDS_OF_WINDOW);
    return FIGHT->status_stays;
}

/* The game calls this instead of its own routine.  actor: whose name is red. */
void status_window(const u8 *party, u32 members, u32 actor)
{
    if (!party)
        return;
    if (CLIPPED) {                                      /* only a part of it */
        FIGHT->status = 0;
        old_status_window(party, members, actor);
        return;
    }
    u32 shown = (actor + 1) << 16 | members;
    const u16 *record = (const u16 *)party;
    for (u32 i = 0; i < MEMBERS * RECORD_SIZE / 2; i++)
        shown = (shown << 5 | shown >> 27) + record[i];
    shown |= 1;                                         /* 0 means: not known */
    if (!FIGHT->status_stays || FIGHT->status != shown)
        old_status_window(party, members, actor);
    FIGHT->status_stays = 0;
    FIGHT->status = shown;
    FIGHT->status_dots = sum_of_words(LINES_OF_WINDOW, WORDS_OF_WINDOW);
}
