/*
 * battle_end.c - how Dark Force and the Profound Darkness die.
 *
 * In the original everything around them turns red and they themselves turn black.  Then one of their colours after the other becomes
 * red, too, until nothing but red is left; it becomes white; and out of the white comes the empty battlefield.  After the last form of
 * the Profound Darkness the screen stays white, and before that beams of light stand on it, a new one every eight frames.
 * Meanwhile the party is not there, as always in the original while something happens to an enemy.
 */
#include "battle.h"

enum { LEVELS = 7, STEP_TIME = 8 };                     /* from a colour to red, to black or to white: seven steps of eight frames */
enum { SOUND_OF_BLOWS = 0xDD, SOUND_OF_THE_LAST = 0xFE, SOUND_AFTER_IT = 0xED };
enum { WHITE_STAYS = 80, WHITE_STAYS_LONG = 249 };      /* frames from the first of the seven steps */

/* In this order the enemy's colours become red. */
static const u8 ORDER[] = {2, 12, 7, 11, 6, 10, 5, 9, 4, 8, 3, 1}, ORDER_OF_THE_LAST[] = {12, 11, 10, 2, 9, 8, 7, 6, 5, 4, 3, 13, 1};

static u32 at_most(u32 number, u32 limit) { return number < limit ? number : limit; }

/* The enemy's colours at this time.  order: `count` numbers of colours; each one takes seven steps of `step` frames. */
static void enemy_colours_at(u32 kind, u32 time, const u8 *order, u32 count, u32 step)
{
    static const u8 bright[8] = {0, 4, 9, 13, 18, 22, 27, 31};
    const u16 *colours = (const u16 *)0x08D4523C + 16 * kind;
    u32 darker = at_most(time / STEP_TIME + 1, LEVELS), begin = LEVELS * STEP_TIME - STEP_TIME + 1;

    for (u32 n = 0; n < count; n++, begin += LEVELS * step) {
        u32 result = 0, colour = colours[order[n]];
        for (u32 part = 0; part < 15; part += 5) {
            u32 level = ((colour >> part & 31) * 7 + 15) / 31;
            level = level > darker ? level - darker : 0;
            if (part == 0 && time >= begin)
                level = at_most((time - begin) / step + 1, LEVELS);
            result |= bright[level > FIGHT->white ? level : FIGHT->white] << part;
        }
        PALETTE[ENEMY_LINE(0) + order[n]] = result;
    }
    FIGHT->new_colours |= 1;
}

/* ---- the beams ---- */

enum { BEAM_COLUMNS = 6, BEAM_TIME = 8, PINK = 1, DARK_PINK, LIGHT_PINK };      /* columns of two dots */
static const u8 COLOURS_OF_BEAM[4] = {WHITE, ENEMY_LINE(0) + 14, ENEMY_LINE(0) + 15, ENEMY_LINE(0)};    /* the enemy does not use these */

static void beam_colours(void)
{
    static const u16 pink[4] = {0, 0x0A6E, 0x062E, 0x0CAE};
    for (u32 i = PINK; i <= LIGHT_PINK; i++)
        PALETTE[COLOURS_OF_BEAM[i]] = gba_colour(pink[i]);
}

/* A beam becomes thinner every two frames.  thin: 0 to 3, or 4 for none; x: even */
static void draw_beam(u32 x, u32 thin)
{
    static const char shapes[5][2 * BEAM_COLUMNS + 1] = {"130000000031", "/1300000031/", "///111111///", "////2222////", "////////////"};
    u32 dots[BEAM_COLUMNS], holes[BEAM_COLUMNS];
    for (u32 i = 0; i < BEAM_COLUMNS; i++) {
        dots[i] = holes[i] = 0;
        for (u32 half = 0; half < 2; half++) {
            char dot = shapes[thin][2 * i + half];
            if (dot == '/')
                holes[i] |= 0xFF << 8 * half;
            else
                dots[i] |= COLOURS_OF_BEAM[dot - '0'] << 8 * half;
        }
    }
    const u16 *from = (const u16 *)PAGE + x / 2;
    volatile u16 *to = (volatile u16 *)0x06000000 + x / 2;
    for (u32 line = 0; line < PARTY_END; line++, from += SCREEN_W / 2, to += SCREEN_W / 2)
        for (u32 i = 0; i < BEAM_COLUMNS; i++)
            to[i] = dots[i] | (holes[i] ? from[i] & holes[i] : 0);
}

/* Between two pictures. */
void next_beam(void)
{
    if (!FIGHT->beam_time)
        return;
    u32 time = FIGHT->beam_time++ - 1;
    if (time % 2)
        return;
    if (time % BEAM_TIME == 0) {
        if (time)
            draw_beam(FIGHT->beam, 4);
        FIGHT->chance = FIGHT->chance * 1103515245 + 12345;
        FIGHT->beam = (FIGHT->chance >> 16) % (SCREEN_W / 2 - BEAM_COLUMNS) * 2;
    }
    draw_beam(FIGHT->beam, time % BEAM_TIME / 2);
}

/* ---- the end ---- */

/* The windows become white together with everything else. */
static void window_colours(u16 *kept, u32 white)
{
    for (u32 i = 0; i < 32; i++) {
        u32 colour = kept[i], result = 0;
        for (u32 part = 0; part < 15; part += 5) {
            u32 level = colour >> part & 31, least = white * 31 / LEVELS;
            result |= (level > least ? level : least) << part;
        }
        PALETTE[WHITE + i] = ((volatile u16 *)0x05000000)[WHITE + i] = result;
    }
}

/* The game draws him only as long as he has hit points. */
static void picture(void *party, u32 members, u8 *enemies, u32 hit_points)
{
    *(u16 *)enemies = hit_points;
    NEW_PICTURE(party, members, enemies, 0, NOBODY);
    *(u16 *)enemies = 0;
    FIGHT->flashing = 1;                                /* the enemy's colours belong to us; a new picture gives them back */
    SHOW_PICTURE();
}

/* The game asks us when an enemy has died; it did this in its own way, with the colours of the smaller picture. */
void wide_enemy_dies(void *party, u32 members, u8 *enemies, u32 kind)
{
    if (kind - DARK_FORCE >= 6)
        return;
    int last = kind == PROFOUND_DARKNESS + 2;
    const u8 *order = last ? ORDER_OF_THE_LAST : ORDER;
    u32 count = last ? sizeof ORDER_OF_THE_LAST : sizeof ORDER, step = last ? 8 : 4;
    u32 colours = (LEVELS - 1) * STEP_TIME + 1, white = colours + count * LEVELS * step - step + 1;
    u32 empty = white + (last ? WHITE_STAYS_LONG : WHITE_STAYS), end = last ? empty : empty + LEVELS * STEP_TIME;
    u16 kept[32];

    FIGHT->party_is_away = 1;
    for (u32 i = 0; i < 32; i++)
        kept[i] = PALETTE[WHITE + i];
    picture(party, members, enemies, 1);
    if (last) {
        beam_colours();
        play(SOUND_OF_THE_LAST);
    }
    for (u32 time = 0; time < end; time++) {
        if (time % 4 == 0 && time < white)
            play(SOUND_OF_BLOWS);
        if (last && time == white - 2)
            play(SOUND_AFTER_IT);
        if (time % STEP_TIME == 0 && time < colours) {
            FIGHT->red = time / STEP_TIME + 1;
            background_colours();
            FIGHT->new_colours |= BACKGROUND_FLASHES;
        }
        if (time >= white && (time - white) % STEP_TIME == 0 && FIGHT->white < LEVELS && time < empty) {
            FIGHT->white++;
            background_colours();
            FIGHT->new_colours |= BACKGROUND_FLASHES;
            if (last)
                window_colours(kept, FIGHT->white);
        }
        if (time < white + LEVELS * STEP_TIME)
            enemy_colours_at(kind, time, order, count, step);
        if (time == white + LEVELS * STEP_TIME) {
            FIGHT->red = 0;                             /* behind the white he disappears */
            FIGHT->nothing_is_left = last;
            take_wide_enemy_away();
            picture(party, members, enemies, 0);
            if (last)
                window_colours(kept, LEVELS);
        }
        if (time >= empty && (time - empty) % STEP_TIME == 0) {
            FIGHT->white--;
            background_colours();
            FIGHT->new_colours |= BACKGROUND_FLASHES;
        }
        if (last && (time == colours || time == white + STEP_TIME))
            FIGHT->beam_time = time == colours;
        WAIT_FOR_PICTURE();
    }
    if (last)
        window_colours(kept, 0);                        /* for a message; the party does not come back */
    else
        FIGHT->party_is_away = 0;
    FIGHT->flashing = 0;
}
