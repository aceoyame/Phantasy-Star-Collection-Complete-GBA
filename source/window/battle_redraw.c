/*
 * battle_redraw.c - what changes between two pictures.
 *
 * Enemies move all the time, and members of the party change their poses.  The game asks for such changes with one of the two
 * routines below; we draw them on the page and tell the game which part of it has to go to the screen with the next picture.
 * The game's own routines put the whole box of an enemy together again, background first.  At full size that would take longer
 * than a frame, and half a monster would move before the other half; draw_changed_cells() does not touch what stays the same.
 */
#include "battle.h"

#define PARTY_COUNT (*(const volatile u32 *)0x0202404C)
/* For the game: this part of the page has changed.  It copies it to the screen after the next picture. */
#define CHANGED_X0  (*(volatile int *)0x02024058)
#define CHANGED_X1  (*(volatile int *)0x0202405C)
#define CHANGED_Y0  (*(volatile int *)0x02024060)
#define CHANGED_Y1  (*(volatile int *)0x02024064)
#define SOMETHING_CHANGED (*(volatile u8 *)0x02028D03)
/* What the game draws over the fighters. */
#define DRAW_NUMBERS ((void (*)(void))(0x088306D4 | 1))                 /* of damage, if there are any just now */
#define DRAW_TARGET ((void (*)(const u8 *, u32))(0x088306C8 | 1))       /* the name of the enemy that is being chosen */
#define TARGET_IS_SHOWN (*(const volatile u8 *)0x02028D0A == 1)
#define TARGET      (*(const volatile u32 *)0x02024054)
#define KEEP_WINDOW ((void (*)(int, int, int, int))(0x0883D498 | 1))    /* an open window stands only on the screen: back to the page */

static u32 finish(struct Box changed)
{
    if (changed.x0 >= changed.x1)
        return 0;
    if (changed.y1 > PARTY_TOP) {                       /* the party stands before the enemies */
        set_clip((struct Box){changed.x0, changed.y0 > PARTY_TOP ? changed.y0 : PARTY_TOP, changed.x1, changed.y1});
        draw_party();
    }
    CLIPPED = 0;
    DRAW_NUMBERS();
    if (TARGET_IS_SHOWN)
        DRAW_TARGET(ENEMY_RECORDS, TARGET);
    KEEP_WINDOW(changed.x0, changed.y0, changed.x1, changed.y1);
    CHANGED_X0 = changed.x0;
    CHANGED_X1 = changed.x1;
    CHANGED_Y0 = changed.y0;
    CHANGED_Y1 = changed.y1;
    SOMETHING_CHANGED = 1;
    return 1;
}

/* Some enemies (a bit for each place) have moved, vanish or are gone.  Returns 0 if there is nothing to show. */
u32 redraw_enemies(u32 places)
{
    struct Box changed = {SCREEN_W, SCREEN_H, 0, 0};

    for (u32 place = 0; place < PLACES; place++)
        if (places & 1 << place)
            draw_changed_cells(place, &changed);
    return finish(changed);
}

/* A member of the party between the columns x0 and x1 looks different now; and perhaps some enemies too. */
u32 redraw_party(u32 places, int x0, int x1)
{
    struct Box changed = {(x0 < 0 ? 0 : x0) & ~3, PARTY_TOP, x1 > SCREEN_W - 4 ? SCREEN_W : (x1 + 3) & ~3, PARTY_END};

    if (others_came_or_went())
        changed.x0 = 0, changed.x1 = SCREEN_W;
    background_box(changed);
    set_clip(changed);
    draw_low_enemies();
    for (u32 place = 0; place < PLACES; place++)
        if (places & 1 << place)
            draw_changed_cells(place, &changed);
    return finish(changed);
}
