/*
 * battle_party.c - the party at the size of the original, from its tiles and maps.
 *
 *     draw_party_member()    in his present pose
 *     draw_swing()           a blow with sword or claw
 *     save_behind(), restore_behind()    for the routines of the game that move only one of them
 */
#include "battle.h"
#include "battle_dots.h"

/* The original has a list for each of the eleven people: size and address of the tiles, then the addresses of the maps, one for
 * each pose.  Behind the third pose of Demi and Wren there are other tiles, for their guns. */
enum { PEOPLE_LISTS = 0x825E, PEOPLE = 11, DEMI = 6, WREN = 7, LOADING = 3 };
enum { CASTING = 1, INVISIBLE = 253, WHITENED = 254 };  /* a pose, and what stands instead of a pose */
#define POSE_WHO    (*(const volatile u8 *)0x02024005)  /* who does something: place in the party */
#define POSE        (*(const volatile u8 *)0x02024006)
#define MOVED_WHO   (*(const volatile u8 *)0x02024007)  /* who stands somewhere else, and where (his middle) */
#define MOVED_TO    (*(const volatile s16 *)0x02025496)
#define SWING_WHO   (*(const volatile u8 *)0x02024008)
#define SWINGS      (*(const volatile u8 *)0x02028D11)
#define SWING_FRAME (*(const volatile u8 *)0x02028D12)
#define PARTY_RECORDS (*(const u8 *const volatile *)0x02024048)
#define PARTY_COUNT (*(const volatile u32 *)0x0202404C)
#define PARTY_SEEN  (*(const volatile u8 *)0x02024004)
#define SWING_PICTURE ((const u8 *(*)(u32 who, u32 frame, const u8 **times, u32 *frames))(0x087F9A2C | 1))   /* 36 x 34 dots */
void old_party_member(u32 place, u32 who);              /* battle.s */

#ifdef MIXED_BATTLES
/* Size, place and pictures of the party are those of the GBA version, and its own routine draws them.  It only has to know when not to. */
void prepare_party(void) { }
int others_came_or_went(void) { return 0; }

void draw_party_member(u32 place, u32 who)
{
    if (!FIGHT->party_is_away && !FIGHT->party_comes_later)
        old_party_member(place, who);
}
#else
struct PartyJob {
    const u16 *cells;
    u32 art, colours, keep;
    int columns, rows, x, y;
    struct Box part;
};

FAST_IN_FIGHTS void party_tiles_fast(const struct PartyJob *job)
{
    const u16 *cell = job->cells;
    u32 colours = job->colours, keep = job->keep;
    for (int row = 0, y = job->y; row < job->rows; row++, y += 8)
        for (int column = 0, x = job->x; column < job->columns; column++, x += 8, cell++) {
            if (x < 0 || x + 8 > SCREEN_W || x + 8 <= job->part.x0 || x >= job->part.x1)
                continue;
            int first = y < job->part.y0 ? job->part.y0 - y : 0, end = y + 8 > job->part.y1 ? job->part.y1 - y : 8;
            int left = x < job->part.x0, right = x + 8 <= job->part.x1;                 /* first and last half of the lines */
            int mirrored = *cell & MIRRORED ? 1 : 0, turned = *cell & UPSIDE_DOWN ? 7 : 0;
            const u16 *tile = ORIGINAL_HALF(job->art + (*cell & TILE_NUMBER) * 32);     /* it stands backwards: original.h */
            u32 *to = (u32 *)(PAGE + (y + first) * SCREEN_W + x);
            for (int line = first; line < end; line++, to += SCREEN_W / 4)
                for (int half = left; half <= right; half++) {
                    u32 bytes = tile[-(line ^ turned) * 2 - (half ^ mirrored)];
                    if (bytes) {
                        u32 dots = mirrored ? four_mirrored_dots(low_byte_first(bytes)) : four_dots(high_byte_first(bytes));
                        to[half] = over(to + half, dots, colours, keep);
                    }
                }
        }
}

/* A new fight begins; the maps of the last one may have been overwritten. */
void prepare_party(void)
{
    for (u32 i = 0; i < 5; i++)
        FIGHT->poses[i].who = 0;
    FIGHT->one_is_casting = 0;
}

/* The present clip, but not the status window: it covers the last line of the party. */
static struct Box party_part(void)
{
    struct Box part = clip();
    if (part.y1 > PARTY_END)
        part.y1 = PARTY_END;
    return part;
}

/* Unpacking the map of a pose takes a while, and poses change seldom. */
static const u16 *pose_cells(u32 place, u32 who, u32 pose, u32 map)
{
    struct Pose *known = FIGHT->poses + (place < 5 ? place : 0);
    if (known->who != who + 1 || known->pose != pose) {
        get_map_slowly(map, 0, known->cells, sizeof known->cells / 2);
        known->who = who + 1;
        known->pose = pose;
    }
    return known->cells;
}

/* A swing with sword or claw exists only as a small picture; it is enlarged. */
void draw_swing(const u8 *picture, int left)
{
    struct Box part = party_part();
    for (int y = 0; y < 34 * 4 / 3; y++)
        for (int x = 0; x < PARTY_SIZE; x++) {
            int to_x = left + x, to_y = PARTY_TOP + y;
            u32 dot = picture[(y * 3 >> 2) * 36 + (x * 3 >> 2)];
            if (dot && to_x >= part.x0 && to_x < part.x1 && to_y >= part.y0 && to_y < part.y1)
                PAGE[to_y * SCREEN_W + to_x] = dot;
        }
}

/* As in the original: who uses a technique or a skill steps into the middle, and the others are not there meanwhile. */
static int one_is_casting(void)
{
    return POSE == CASTING && POSE_WHO < PARTY_COUNT && POSE_WHO < 5;
}

/* Returns 1 if others are there now than when it was asked the last time. */
int others_came_or_went(void)
{
    u32 casting = one_is_casting(), before = FIGHT->one_is_casting;
    FIGHT->one_is_casting = casting;
    return casting != before;
}

void draw_party_member(u32 place, u32 who)
{
    static const u8 middle[5] = {120, 72, 168, 24, 216};
    u32 list, pose = 0, art;
    int x, columns = 6, white = 0;

    if (FIGHT->party_is_away || FIGHT->party_comes_later || (place < 5 && !(PARTY_SEEN & 1 << place)))
        return;
    if (who >= PEOPLE) {
        old_party_member(place, who);
        return;
    }
    x = MOVED_WHO == place ? MOVED_TO : place < 5 ? middle[place] : 120;
    if (one_is_casting() && place < 5) {
        if (POSE_WHO != place)
            return;
        x = middle[0];
    }
    if (POSE_WHO == place) {
        pose = POSE;
        if (pose == INVISIBLE)
            return;
        if (pose == WHITENED)
            white = 1, pose = 0;
    } else if (SWINGS && SWING_WHO == place) {
        const u8 *times, *picture;
        u32 frames;
        picture = SWING_PICTURE(who, SWING_FRAME, &times, &frames);
        if (picture) {
            draw_swing(picture, x - PARTY_SIZE / 2);
            return;
        }
    }
    list = PEOPLE_LISTS + half_at(PEOPLE_LISTS + 2 * who);
    art = long_at(list + 2);
    list += 6;
    if ((who == DEMI || who == WREN) && pose >= 3) {
        art = long_at(list + 12);
        list += 4;
        if (who == WREN && pose == LOADING)
            columns = 7;
    }
    struct PartyJob job = {pose_cells(place, who, pose, long_at(list + 4 * pose)), art,
                           (white ? WHITE : LINE_WINDOWS) * 0x01010101u, white ? 0 : ~0u, columns, 6,
                           (x - columns * 4) & ~3, PARTY_TOP, party_part()};
    IN_FAST_ROOM(party_tiles_fast)(&job);
}
#endif

/* The game draws the party before the enemies.  If one of them reaches down to it, that would be too early: then draw_enemy() calls
 * this afterwards. */
void draw_party(void)
{
    FIGHT->party_comes_later = 0;
    if (PARTY_RECORDS)
        for (u32 place = 0; place < PARTY_COUNT && place < 5; place++)
            draw_party_member(place, PARTY_RECORDS[62 * place + KIND]);
}

#ifndef MIXED_BATTLES
/*
 * Some routines of the game redraw only one member of the party.  They keep what is behind him, with him or without him, in one
 * of three small rooms; ours are bigger and stand elsewhere, and two are enough, because attacks and falls never happen together.
 */
static u32 *behind(const u8 *game_room)
{
    return FIGHT->behind[game_room > (const u8 *)0x02029800];
}

static void copy_square(u32 *to, u32 to_line, const u32 *from, u32 from_line)
{
    for (int y = 0; y < PARTY_SIZE; y++, to += to_line / 4, from += from_line / 4)
        for (int i = 0; i < PARTY_SIZE / 4; i++)
            to[i] = from[i];
}

void save_behind(const u8 *game_room, int left)
{
    copy_square(behind(game_room), PARTY_SIZE, (u32 *)(PAGE + PARTY_TOP * SCREEN_W + (left & ~3)), SCREEN_W);
}

void restore_behind(const u8 *game_room, int left)
{
    copy_square((u32 *)(PAGE + PARTY_TOP * SCREEN_W + (left & ~3)), SCREEN_W, behind(game_room), PARTY_SIZE);
}
#endif
