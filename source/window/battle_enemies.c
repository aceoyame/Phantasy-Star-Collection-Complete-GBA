/*
 * battle_enemies.c - the enemies at the size of the original, from the full-size tiles that the GBA version has.
 *
 * An enemy is a map of cells of 8x8 dots.  Up to six parts of it move, each with pictures and times of its own; a picture is a
 * row of tiles that takes the place of others.  Putting a whole enemy together takes longer than a frame.  Therefore
 * FIGHT->drawn remembers what the page shows in every cell, and between two pictures only those cells are drawn that change.
 *
 * A cell is 8 dots wide and high; those of the wide enemies are shown at three quarters, that is 6 dots.
 *
 *     draw_enemy()           a whole enemy, over what the page shows; the game calls it when it puts a new picture together
 *     draw_changed_cells()   only what changed, together with the background; for battle_redraw.c
 *     background_was_drawn() somebody has painted over the enemies
 *     enemy_area()           the part of the picture that an enemy covers, for the game
 *     enemy_colours()        every enemy has a line of colours of his own,
 *     hit_tick()             so that he can turn white without being drawn again;
 *     show_colours()         between two pictures
 */
#include "battle.h"
#include "battle_dots.h"

/* What stands in a cell: the number of a tile (bits 0-9), how far it has vanished (bits 10-14, 0: not at all), and */
enum { MOVING_PART = 0x8000, NUMBER = 0x3FF, STEP = 0x400, STEPS = 31, NOTHING = 0xFFFF, UNKNOWN = 0xFFFE };

/* ---- which tile stands where ---- */

/* The game's tables of the moving parts; `part` counts through all four places, six for each. */
#define PARTS       ((const volatile u8 *)0x02028D1C)   /* how many an enemy has */
#define PICTURE     ((const volatile u8 *)0x02028D40)   /* which picture the part shows now */
#define PICTURES    ((const u8 *)0x02028D58)            /* how many it has */
#define FIRST_TILE  ((const u8 *)0x02028D70)            /* the tiles that it replaces */
#define TILE_COUNT  ((const u8 *)0x02028D88)
#define SOURCE_TILE ((const u8 *)0x02028DA0)            /* for each of its 18 pictures the first of the moving tiles */
enum { PARTS_PER_ENEMY = 6, PICTURES_PER_PART = 18 };
/* Its list of what stands where, for each number of a tile in the map, and for which pictures that list was made. */
enum { LISTED_TILES = 288 };
#define LIST(place)  ((u16 *)0x02025498 + (place) * LISTED_TILES)
#define LIST_IS_MADE ((u8 *)0x02028D20)
#define LIST_KIND    ((u8 *)0x02028D24)
#define LIST_PICTURE ((u8 *)0x02028D28)

static const u16 *tiles_now(u32 place, u32 kind)
{
    u16 *list = LIST(place);
    int renew = !LIST_IS_MADE[place] || LIST_KIND[place] != kind;

    if (renew) {
        u32 still = ENEMY_ART[kind].still_size / 32;
        for (u32 tile = 0; tile < LISTED_TILES; tile++)
            list[tile] = tile < still ? tile : NOTHING;
        LIST_KIND[place] = kind;
        LIST_IS_MADE[place] = 1;
    }
    if (!ENEMY_KNOWN[place] || ENEMY_KIND[place] != kind)
        return list;
    for (u32 i = 0; i < PARTS[place]; i++) {
        u32 part = place * PARTS_PER_ENEMY + i, picture = PICTURE[part];
        if (picture >= PICTURES[part])
            picture = 0;
        if (!renew && LIST_PICTURE[part] == picture)
            continue;
        renew = 1;                                      /* the parts behind it may lie on the same tiles */
        LIST_PICTURE[part] = picture;
        u32 code = MOVING_PART | SOURCE_TILE[part * PICTURES_PER_PART + picture];
        for (u32 tile = FIRST_TILE[part], end = tile + TILE_COUNT[part]; tile < end && tile < LISTED_TILES; tile++)
            list[tile] = code++;
    }
    return list;
}

/* ---- vanishing ---- */

/*
 * A defeated enemy vanishes tile by tile.  For every tile of its map there is a key: when it begins, in units of eight steps, and
 * which of four rows of masks it uses.  Its lowest line begins first, each other line one step after the one below, and after 16
 * steps nothing is left of a line.  A few tiles stand in several places of the map and have a second key.
 */
#define VANISHING_LISTS ((const struct { u32 first, count; } *)0x08D4655C)      /* for each kind */
#define VANISHING_KEYS  ((const u8 *)0x08D46A24)
#define MORE_KEYS_OF    ((const u8 *)0x08C7A3AC)        /* for each kind the first of its entries, and that of the next kind */
#define MORE_KEYS       ((const u8 (*)[2])0x08C7A4E4)   /* tile, key */
#define VANISHING_TIME  ((const volatile u8 *)0x02028F50)
#define DOTS_LEFT       ((const u32 (*)[16][4])0x08C7FB78)      /* for odd and even lines; step; row.  The first byte in the upper bits */
enum { TIME_OF_A_TILE = 7 + 15 };

static void take_dots(u32 *masks, u32 row, int step)
{
    step -= 7;
    for (u32 line = 0; line < 8; line++, step++)
        if (step >= 0)
            masks[line] &= step < 16 ? DOTS_LEFT[~line & 1][step][row] : 0;
}

/* What a tile looks like at a given time.  masks, if somebody wants to know which dots are left: one for each of its eight lines. */
enum Vanishing { NOT_YET, JUST_NOW, GONE };

__attribute__((optimize("O2"))) static enum Vanishing vanishing(u32 kind, u32 tile, u32 time, u32 *masks)
{
    const u8 (*more)[2] = MORE_KEYS + MORE_KEYS_OF[kind], (*end)[2] = MORE_KEYS + MORE_KEYS_OF[kind + 1];
    u32 key = tile < VANISHING_LISTS[kind].count ? VANISHING_KEYS[VANISHING_LISTS[kind].first + tile] : 0;
    enum Vanishing state = NOT_YET;

    for (;; more++) {
        int since = key ? (int)time - (int)(key - 1) / 4 * 8 : -1;
        if (since > TIME_OF_A_TILE)
            return GONE;
        if (since >= 0) {
            state = JUST_NOW;
            if (masks)
                take_dots(masks, (key - 1) & 3, since);
        }
        while (more < end && (*more)[0] != tile)
            more++;
        if (more >= end)
            return state;
        key = (*more)[1];
    }
}

/* ---- an enemy and its cells ---- */

/* battle.py wrote this table: how many columns and lines at the edges of an enemy are always empty, and whether his first tile (of
 * those that do not move) is; the rest is for the game. */
struct EnemyBox { u8 empty_left, empty_right, empty_top, empty_tile; u32 width, height, top; };
#define ENEMY_BOXES ((const struct EnemyBox *)0x08D5A994)

/*
 * Where an enemy stands.  Some groups are wider than our window, by up to eight dots at each side: those at the edge move
 * inwards.  And the tallest enemies would lose up to 18 lines at the top: they stand lower, behind the party.
 */
struct Corner { int x, y; };

#ifndef MIXED_BATTLES
static int size_of_cells(u32 kind) { return is_wide(kind) ? 6 : 8; }
#else
static int size_of_cells(u32 kind) { return is_wide(kind) || !is_ours(kind) ? 6 : 8; }

/* Where the middle of an enemy stands in our picture. */
static int middle_of(u32 place) { return (ENEMY_PLACE[place] & 0x7F) * 6; }                     /* as the GBA version: three quarters */

/* An enemy that is not ours but helps one of ours, Igglanova's Xanafalgues for example, has the size of the GBA version.  The game's tiles are not
 * made for our small cells, therefore these kinds have some of their own: mixed.py.  The last entry has the kind 0xFFFFFFFF. */
struct SmallArt { u32 kind; const u8 *moving, *still; };
#define SMALL_ART ((const struct SmallArt *)SMALL_ART_AT)
#endif

static struct Corner corner_of(u32 place, u32 kind)
{
    const struct EnemyBox *box = ENEMY_BOXES + kind;
    int width = ENEMY_ART[kind].columns * 8, x = (ENEMY_PLACE[place] & 0x7F) * 8 - width / 2 - LEFT;
    int y = FLOOR_LINE - (int)ENEMY_ART[kind].rows * 8;

    if (is_wide(kind))
        return (struct Corner){(x + LEFT) * 3 / 4, 0};
#ifdef MIXED_BATTLES
    if (size_of_cells(kind) == 6)
        return (struct Corner){(middle_of(place) - (int)ENEMY_ART[kind].columns * 3) & ~1, FLOOR_LINE - (int)ENEMY_ART[kind].rows * 6};
    x = (middle_of(place) - width / 2) & ~3;
#endif
    if (x + box->empty_left < 0)
        x = 0;
    else if (x + width - box->empty_right > SCREEN_W)
        x = SCREEN_W - width;
    if (y + box->empty_top < -2)
        y = -(int)box->empty_top & ~1;
    return (struct Corner){x, y};
}

struct Enemy {
    struct Corner at;                                   /* upper left, in our picture */
    int columns, rows, size;                            /* how many cells, and how many dots one of them has */
    const u16 *map, *tiles;
    const u8 *moving, *still;
    u32 colours, place, kind;
    u32 body, colours_of_body;                          /* Zio: his face, then from this cell on his body with other colours */
    u32 vanishes;                                       /* 0, or from 1 to STEPS - 1: a number that changes with every step */
};

static void find_enemy(struct Enemy *enemy, u32 place, u32 kind)
{
    const struct EnemyArt *art = ENEMY_ART + kind;
    enemy->columns = art->columns;
    enemy->rows = art->rows;
    enemy->size = size_of_cells(kind);
    enemy->map = (const u16 *)(ENEMY_MAPS + art->map);
    enemy->moving = MOVING_TILES + art->moving;
    enemy->still = STILL_TILES + art->still;
#ifdef MIXED_BATTLES
    if (enemy->size == 6 && !is_wide(kind))
        for (const struct SmallArt *small = SMALL_ART; small->kind != ~0u; small++)
            if (small->kind == kind)
                enemy->moving = small->moving, enemy->still = small->still;
#endif
    enemy->colours = ENEMY_LINE(place) * 0x01010101u;
    enemy->body = ~0u;
    if (is_zio(kind)) {
        enemy->colours = LINE_FACE * 0x01010101u;
        enemy->colours_of_body = LINE_ZIO * 0x01010101u;
        enemy->body = ROWS_OF_THE_FACE * art->columns;
    }
    enemy->place = place;
    enemy->kind = kind;
    enemy->vanishes = ENEMY_DISSOLVES >> place & 1 ? 1 + VANISHING_TIME[place] / 2 % (STEPS - 1) : 0;
    enemy->tiles = tiles_now(place, kind);
    enemy->at = corner_of(place, kind);
}

static int is_visible(u32 place)
{
    return place < ENEMY_COUNT && ENEMY_RECORDS && (*(const u16 *)ENEMY_RECORD(place) || ENEMY_DISSOLVES & 1 << place);
}

static u32 code_of_cell(const struct Enemy *enemy, u32 cell)
{
    u32 tile = enemy->map[cell] & TILE_NUMBER, code = tile < LISTED_TILES ? enemy->tiles[tile] : NOTHING;

    if (is_zio(enemy->kind) && cell < enemy->body && !zios_face_is_there())
        return NOTHING;
    if (code != NOTHING && enemy->vanishes) {
        enum Vanishing state = vanishing(enemy->kind, tile, VANISHING_TIME[enemy->place], 0);
        return state == GONE ? NOTHING : state == JUST_NOW ? code + enemy->vanishes * STEP : code;
    }
    return code;
}

/* ---- drawing a cell ---- */

struct Cell {
    u32 *to;
    const u32 *under, *lines, *masks;                   /* what lies behind it; the tile; for a vanishing enemy a mask for each line */
    u32 colours, turned;                                /* turned: MIRRORED and UPSIDE_DOWN */
    int line, end, left, right;                         /* its lines from line to end - 1; first and last half of them, 0 and 1 */
    u32 next_under;                                     /* only for small cells: halfwords from one line of `under` to the next one */
};

FAST_IN_OTHER_FIGHTS void part_of_cell(const struct Cell *cell)
{
    const u32 *under = cell->under;
    u32 *to = cell->to, colours = cell->colours;
    int mirrored = cell->turned & MIRRORED ? 1 : 0, turned = cell->turned & UPSIDE_DOWN ? 7 : 0;

    for (int line = cell->line; line < cell->end; line++, to += SCREEN_W / 4, under += SCREEN_W / 4) {
        u32 dots = cell->lines[line ^ turned];
        if (cell->masks)
            dots &= cell->masks[line ^ turned];
        for (int half = cell->left; half <= cell->right; half++) {
            u32 bytes = half ^ mirrored ? dots >> 16 : dots & 0xFFFF;
            to[half] = over(under + half, mirrored ? four_mirrored_dots(high_byte_first(bytes)) : four_dots(low_byte_first(bytes)),
                            colours, ~0u);
        }
    }
}

/* The most frequent case: a whole cell, and nothing special. */
FAST_IN_OTHER_FIGHTS void whole_cell(u32 *to, const u32 *under, const u32 *lines, u32 colours, u32 turned)
{
    int next = 1;
    if (turned & UPSIDE_DOWN)
        lines += 7, next = -1;
    for (u32 n = 8; n; n--, lines += next, to += SCREEN_W / 4, under += SCREEN_W / 4) {
        u32 dots = *lines, one = dots & 0xFFFF, two = dots >> 16;
        if (turned & MIRRORED) {
            to[0] = two ? over(under, four_mirrored_dots(high_byte_first(two)), colours, ~0u) : under[0];
            to[1] = one ? over(under + 1, four_mirrored_dots(high_byte_first(one)), colours, ~0u) : under[1];
        } else {
            to[0] = one ? over(under, four_dots(low_byte_first(one)), colours, ~0u) : under[0];
            to[1] = two ? over(under + 1, four_dots(low_byte_first(two)), colours, ~0u) : under[1];
        }
    }
}

/*
 * The cells of a wide enemy are shown at three quarters: six dots in six lines.  small_tiles.py has prepared their tiles: a word for
 * each line, four bits for each dot, the left one in the lowest bits, and bit 31 if there is no hole.  The cells need not begin at
 * the beginning of a word on the page.
 */
INLINE u32 turn_around(u32 dots)                        /* six dots, the last one first */
{
    dots = (dots >> 4 & 0x0F0F0F) | (dots & 0x0F0F0F) << 4;
    return dots >> 16 | (dots & 0x00FF00) | (dots & 0x0000FF) << 16;
}

/* A whole cell over what the page shows. */
FAST_IN_WIDE_FIGHTS void small_cell(u16 *to, const u32 *lines, u32 colours, u32 turned)
{
    int next = 1;
    if (turned & UPSIDE_DOWN)
        lines += 5, next = -1;
    for (u32 n = 6; n; n--, lines += next, to += SCREEN_W / 2) {
        u32 dots = *lines, solid = dots >> 31;
        if (!dots)
            continue;
        dots &= 0xFFFFFF;
        if (turned & MIRRORED)
            dots = turn_around(dots);
        u32 *word = (u32 *)to;
        u16 *rest = to + 2;
        if ((u32)to & 2) {                              /* the first two dots alone, then four */
            word = (u32 *)(to + 1);
            rest = to;
            dots = dots >> 8 | dots << 16;
        }
        u32 four = dots & 0xFFFF, two = dots >> 16;
        four = (four | four << 8) & 0x00FF00FF;
        four = (four | four << 4) & 0x0F0F0F0F;
        if (solid) {
            *word = four | colours;
            *rest = (two & 0x0F) | (two & 0xF0) << 4 | colours;
            continue;
        }
        *word = over(word, four, colours, ~0u);
        u32 both = *rest;
        if (two & 0x0F)
            both = (both & 0xFF00) | (colours & 0x00FF) | (two & 0x0F);
        if (two & 0xF0)
            both = (both & 0x00FF) | (colours & 0xFF00) | (two & 0xF0) << 4;
        *rest = both;
    }
}

/* A part of a cell, or with masks because he vanishes, or with something else behind him.  Here `left` and `right` count pairs of dots,
 * 0 to 2, and `to` and `under` are the places of the first pair. */
FAST_IN_WIDE_FIGHTS void part_of_small_cell(const struct Cell *cell)
{
    const u16 *under = (const u16 *)cell->under;
    u16 *to = (u16 *)cell->to;
    u32 colours = cell->colours;

    for (int line = cell->line; line < cell->end; line++, to += SCREEN_W / 2, under += cell->next_under) {
        u32 number = cell->turned & UPSIDE_DOWN ? 5 - line : line, dots = cell->lines[number] & 0xFFFFFF;
        if (cell->masks)
            dots &= cell->masks[number];
        if (cell->turned & MIRRORED)
            dots = turn_around(dots);
        dots >>= 8 * cell->left;
        for (int pair = cell->left; pair <= cell->right; pair++, dots >>= 8) {
            u32 both = under[pair];
            if (dots & 0x0F)
                both = (both & 0xFF00) | (colours & 0x00FF) | (dots & 0x0F);
            if (dots & 0xF0)
                both = (both & 0x00FF) | (colours & 0xFF00) | (dots & 0xF0) << 4;
            to[pair] = both;
        }
    }
}

/* The fast room holds the routines for small cells only in the fights with a wide enemy.  Small helpers of others are drawn from the ROM. */
#ifdef MIXED_BATTLES
#define SMALL_CELL_ROUTINE(routine) (wide_kind() ? WIDE_IN_FAST_ROOM(routine) : &(routine))
#else
#define SMALL_CELL_ROUTINE(routine) WIDE_IN_FAST_ROOM(routine)
#endif

/* The next cell, from this one on, that shows something else than it should. */
FAST_IN_FIGHTS u32 next_changed(const u16 *map, const u16 *tiles, const u16 *drawn, u32 cell, u32 cells)
{
    for (; cell < cells; cell++) {
        u32 tile = map[cell] & TILE_NUMBER;
        if (drawn[cell] != (tile < LISTED_TILES ? tiles[tile] : NOTHING))
            break;
    }
    return cell;
}

static const u32 *picture_of(const struct Enemy *enemy, u32 code)
{
    static const u32 empty[8];
    return code == NOTHING ? empty : (const u32 *)((code & MOVING_PART ? enemy->moving : enemy->still) + (code & NUMBER) * 32);
}

/* Colours, picture and masks of a cell. */
static void prepare_cell(struct Cell *job, const struct Enemy *enemy, u32 cell, u32 code, u32 *masks)
{
    job->lines = picture_of(enemy, code);
    job->colours = cell < enemy->body ? enemy->colours : enemy->colours_of_body;
    job->turned = enemy->map[cell];
    job->next_under = SCREEN_W / 2;
    job->masks = 0;
    if (code == NOTHING || !(code / STEP & STEPS))
        return;
    job->masks = masks;
    for (u32 line = 0; line < 8; line++)
        masks[line] = ~0u;
    vanishing(enemy->kind, enemy->map[cell] & TILE_NUMBER, VANISHING_TIME[enemy->place], masks);
    for (u32 line = 0; line < 8; line++) {              /* here the left dot is in the highest bits */
        u32 mask = swap_bytes(masks[line]);
        if (enemy->size == 8) {
            masks[line] = mask;
        } else if (line % 4 < 3) {                      /* without every fourth line and dot, in the order of small_tiles.py */
            mask = (mask >> 4 & 0x0F0F0F0F) | (mask & 0x0F0F0F0F) << 4;
            masks[line - line / 4] = (mask & 0xFFF) | (mask >> 4 & 0xFFF000);
        }
    }
}

/* Draws the part of a cell that lies in the box.  fresh: together with the background, or over what the page shows. */
static void draw_cell(const struct Enemy *enemy, u32 cell, u32 code, int x, int y, const struct Box *part, int fresh)
{
    u32 masks[8];
    struct Cell job;

    job.line = y < part->y0 ? part->y0 - y : 0;
    job.end = y + enemy->size > part->y1 ? part->y1 - y : enemy->size;
    if (enemy->size == 8) {
        job.left = x < part->x0;
        job.right = x + 8 <= part->x1;
    } else {
        job.left = x < part->x0 ? (part->x0 - x) / 2 : 0;
        job.right = x + 6 > part->x1 ? (part->x1 - x) / 2 - 1 : 2;
    }
    if (job.line >= job.end)
        return;
    prepare_cell(&job, enemy, cell, code, masks);
    job.to = (u32 *)(PAGE + (y + job.line) * SCREEN_W + x);
    job.under = fresh ? (u32 *)((u8 *)BACKGROUND_LINE(y + job.line) + x) : job.to;
    if (enemy->size == 8)
        IN_FAST_ROOM(part_of_cell)(&job);
    else
        SMALL_CELL_ROUTINE(part_of_small_cell)(&job);
}

/* ---- the Profound Darkness ---- */

/*
 * It is so large that it would take longer than a frame to draw it again and again.  Therefore it stands in the background itself
 * (BACKGROUND_LINE), and comes to the page together with it.  That is possible because what is behind it can be drawn at any time:
 * the sky repeats itself (battle_background.c).
 */
static int lives_in_background(u32 kind) { return kind - PROFOUND_DARKNESS < 3; }

static void widen(struct Box *box, int x, int y, int size);

/* Draws the cells that look different now, in the background and on the page.  If `changed` is not 0, the box becomes wider by them. */
static void renew_in_background(u32 kind, int visible, struct Box *changed)
{
    struct Drawn *drawn = DRAWN(0);
    struct Enemy enemy;
    u32 masks[8];
    struct Cell job;

    find_enemy(&enemy, 0, kind);
    u32 cells = enemy.columns * enemy.rows;
    if (drawn->kind != kind + 1) {                      /* so far there is only the sky */
        for (u32 cell = 0; cell < cells; cell++)
            drawn->cells[cell] = NOTHING;
        drawn->kind = kind + 1;
        drawn->x = drawn->y = 0;
    }
    before_a_change();
    job.line = job.left = 0;
    job.end = 6;
    job.right = 2;
    for (u32 cell = 0; cell < cells; cell++) {
        if (visible && !enemy.vanishes) {
            cell = IN_FAST_ROOM(next_changed)(enemy.map, enemy.tiles, drawn->cells, cell, cells);
            if (cell == cells)
                break;
        } else if (drawn->cells[cell] == NOTHING) {
            continue;
        }
        u32 code = visible ? code_of_cell(&enemy, cell) : NOTHING;
        if (code == drawn->cells[cell])
            continue;
        drawn->cells[cell] = code;
        u32 row = cell / enemy.columns, x = (cell - row * enemy.columns) * 6, y = row * 6;
        u16 *to = (u16 *)BACKGROUND_LINE(0) + (y * SCREEN_W + x) / 2, *page = (u16 *)PAGE + (y * SCREEN_W + x) / 2;
        prepare_cell(&job, &enemy, cell, code, masks);
        job.to = (u32 *)to;
        job.under = (const u32 *)(FIGHT->sky_line + x / 2);
        job.next_under = 0;
        WIDE_IN_FAST_ROOM(part_of_small_cell)(&job);
        for (u32 line = 0; line < 6; line++, to += SCREEN_W / 2, page += SCREEN_W / 2)
            page[0] = to[0], page[1] = to[1], page[2] = to[2];
        if (changed)
            widen(changed, x, y, 6);
    }
    after_a_change();
}

/* For the change of form, and for its death. */
void draw_wide_enemy_into_background(void) { renew_in_background(ENEMY_RECORD(0)[KIND], 1, 0); }

void take_wide_enemy_away(void)
{
    u32 kind = ENEMY_RECORD(0)[KIND];
    if (lives_in_background(kind))
        renew_in_background(kind, 0, 0);
}

/* ---- the whole enemy ---- */

static int cell_is_inside(int x, int y, int size, const struct Box *box)
{
    return x >= box->x0 && x + size <= box->x1 && (y >= box->y0 || box->y0 == 0) && y + size <= box->y1;
}

static int cell_is_outside(int x, int y, int size, const struct Box *box)
{
    return x + size <= box->x0 || x >= box->x1 || y + size <= box->y0 || y >= box->y1;
}

/* The usual case, as fast as possible: a row of cells that lie completely in the part that is to be drawn. */
__attribute__((optimize("O2"))) static void draw_row(const struct Enemy *enemy, u16 *drawn, u32 cell, u32 count, u32 *to)
{
    const u16 *map = enemy->map + cell, *tiles = enemy->tiles, *end = map + count;
    int small = enemy->size == 6;
#ifdef MIXED_BATTLES
    u32 empty = is_ours(enemy->kind) && ENEMY_BOXES[enemy->kind].empty_tile ? 0 : NOTHING;
#else
    u32 empty = ENEMY_BOXES[enemy->kind].empty_tile ? 0 : NOTHING;
#endif
    void (*whole)(u32 *, const u32 *, const u32 *, u32, u32) = IN_FAST_ROOM(whole_cell);
    void (*whole_small)(u16 *, const u32 *, u32, u32) = SMALL_CELL_ROUTINE(small_cell);

    for (drawn += cell; map < end; cell++, drawn++, to = (u32 *)((u8 *)to + enemy->size)) {
        u32 turned = *map++, tile = turned & TILE_NUMBER, code = tile < LISTED_TILES ? tiles[tile] : NOTHING;
        *drawn = code;
        if (code == NOTHING || code == empty)
            continue;
        const u32 *lines = (const u32 *)((code & MOVING_PART ? enemy->moving : enemy->still) + (code & NUMBER) * 32);
        u32 colours = cell < enemy->body ? enemy->colours : enemy->colours_of_body;
        if (small)
            whole_small((u16 *)to, lines, colours, turned);
        else
            whole(to, to, lines, colours, turned);
    }
}

static void draw_over_page(u32 place, u32 kind, const struct Box *part)
{
    struct Drawn *drawn = DRAWN(place);
    struct Enemy enemy;
    u32 cell = 0;

    if (lives_in_background(kind)) {
        renew_in_background(kind, 1, 0);
        return;
    }
    find_enemy(&enemy, place, kind);
    if (drawn->kind != kind + 1 || drawn->x != enemy.at.x) {
        for (int i = 0; i < enemy.columns * enemy.rows; i++)
            drawn->cells[i] = UNKNOWN;
        drawn->kind = kind + 1;
        drawn->x = enemy.at.x;
        drawn->y = enemy.at.y;
    }
    /* the columns that lie completely in this part, from first to last - 1 */
    int first = enemy.columns, last = 0;
    for (int column = 0, x = enemy.at.x; column < enemy.columns; column++, x += enemy.size)
        if (x >= part->x0 && x + enemy.size <= part->x1) {
            if (first > column)
                first = column;
            last = column + 1;
        }
    if (enemy.vanishes || (is_zio(kind) && !zios_face_is_there()))
        last = 0;
    for (int row = 0; row < enemy.rows; row++)
        for (int column = 0; column < enemy.columns; column++, cell++) {
            int x = enemy.at.x + column * enemy.size, y = enemy.at.y + row * enemy.size;
            if (column == first && last && y >= 0 && y >= part->y0 && y + enemy.size <= part->y1) {
                draw_row(&enemy, drawn->cells, cell, last - first, (u32 *)(PAGE + y * SCREEN_W + x));
                cell += last - first - 1;
                column = last - 1;
                continue;
            }
            if (x < 0 || x >= SCREEN_W || cell_is_outside(x, y, enemy.size, part))
                continue;
            u32 code = code_of_cell(&enemy, cell);
            if (code != NOTHING)
                draw_cell(&enemy, cell, code, x, y, part, 0);
            if (cell_is_inside(x, y, enemy.size, part))
                drawn->cells[cell] = code;
            else if (drawn->cells[cell] != code)
                drawn->cells[cell] = UNKNOWN;
        }
}

static void cover(struct Drawn *drawn)
{
    int cells = drawn->kind ? ENEMY_ART[drawn->kind - 1].columns * ENEMY_ART[drawn->kind - 1].rows : 0;
    if (cells && lives_in_background(drawn->kind - 1))
        return;
    for (u16 *cell = drawn->cells; cells > 0; cells--)
        *cell++ = NOTHING;
}

void all_enemies_were_covered(void)
{
    for (u32 place = 0; place < PLACES; place++) {
        cover(DRAWN(place));
        if (wide_kind())
            break;
    }
}

static int is_low(u32 kind)
{
#ifdef MIXED_BATTLES
    if (size_of_cells(kind) == 6)
        return is_wide(kind);
    return ENEMY_ART[kind].rows * 8 > ENEMY_BOXES[kind].empty_top + PARTY_TOP + 0u;
#else
    return is_wide(kind) || ENEMY_ART[kind].rows * 8 > ENEMY_BOXES[kind].empty_top + FLOOR_LINE + 2u;
#endif
}

/* The game calls this instead of its own routine, which had many more arguments.  Returns 1: it is drawn. */
int draw_enemy(u32 place, u32 kind)
{
    struct Box part = clip();

    draw_over_page(place, kind, &part);
    if (is_low(kind) && part.y1 > PARTY_TOP) {          /* the party stands before him */
        int clipped = CLIPPED;
        set_clip((struct Box){part.x0, part.y0 > PARTY_TOP ? part.y0 : PARTY_TOP, part.x1, part.y1});
        draw_party();
        set_clip(part);
        CLIPPED = clipped;
    }
    return 1;
}

int low_enemies_are_there(void)
{
    for (u32 place = 0; place < PLACES; place++)
        if (is_visible(place) && is_low(ENEMY_RECORD(place)[KIND]))
            return 1;
    return 0;
}

/* The part of the low ones that lies in the present clip. */
void draw_low_enemies(void)
{
    struct Box part = clip();
    for (u32 place = 0; place < PLACES; place++)
        if (is_visible(place) && is_low(ENEMY_RECORD(place)[KIND]))
            draw_over_page(place, ENEMY_RECORD(place)[KIND], &part);
}

/* Returns 0 if there is nothing to see of this enemy. */
int enemy_area(u32 place, int *x0, int *y0, int *x1, int *y1)
{
    if (!((int (*)(u32, int *, int *, int *, int *))0x08CB71FC)(place, x0, y0, x1, y1))
        return 0;
    u32 kind = ENEMY_RECORD(place)[KIND];
    struct Corner at = corner_of(place, kind);
    int right = at.x + (int)ENEMY_ART[kind].columns * size_of_cells(kind);
    *x0 = at.x < 0 ? 0 : at.x;
    *y0 = at.y < 0 ? 0 : at.y;
    *x1 = right > SCREEN_W ? SCREEN_W : right;
    *y1 = at.y + (int)ENEMY_ART[kind].rows * size_of_cells(kind);
    return 1;
}

/* ---- what changed ---- */

void background_was_drawn(struct Box box)
{
    for (u32 place = 0; place < PLACES; place++) {
        struct Drawn *drawn = DRAWN(place);
        if (!drawn->kind)
            continue;
        if (lives_in_background(drawn->kind - 1))
            break;
        int columns = ENEMY_ART[drawn->kind - 1].columns, rows = ENEMY_ART[drawn->kind - 1].rows, size = size_of_cells(drawn->kind - 1);
        u16 *cell = drawn->cells;
        for (int y = drawn->y; rows--; y += size) {
            if (y + size <= box.y0 || y >= box.y1) {
                cell += columns;
                continue;
            }
            for (int x = drawn->x, end = x + columns * size; x < end; x += size, cell++)
                if (!cell_is_outside(x, y, size, &box) && *cell != NOTHING)
                    *cell = cell_is_inside(x, y, size, &box) ? NOTHING : UNKNOWN;
        }
#ifdef MIXED_BATTLES
        if (is_wide(drawn->kind - 1))
#else
        if (size == 6)
#endif
            break;                                      /* he has taken the room of the others */
    }
}

/* Which others stand so close that they share cells with this one?  Only where they had to move inwards. */
static u32 neighbours(u32 place, const struct Enemy *enemy)
{
    u32 found = 0;
    for (u32 other = 0; other < PLACES; other++)
        if (other != place && is_visible(other)) {
            u32 kind = ENEMY_RECORD(other)[KIND];
            int x = corner_of(other, kind).x;
#ifdef MIXED_BATTLES
            if (size_of_cells(kind) != enemy->size)
                continue;                               /* never closer than side by side: mixed.py, check_helpers() */
            if (x < enemy->at.x + enemy->columns * enemy->size && enemy->at.x < x + (int)ENEMY_ART[kind].columns * enemy->size)
#else
            if (x < enemy->at.x + enemy->columns * 8 && enemy->at.x < x + (int)ENEMY_ART[kind].columns * 8)
#endif
                found |= 1 << other;
        }
    return found;
}

/* Another enemy's cell at the same place, if it has one there. */
static int draw_cell_of_other(u32 place, int x, int y, const struct Box *window, int fresh)
{
    struct Enemy enemy;
    find_enemy(&enemy, place, ENEMY_RECORD(place)[KIND]);
#ifdef MIXED_BATTLES
    int column = (x - enemy.at.x) / enemy.size, row = (y - enemy.at.y) / enemy.size;
#else
    int column = (x - enemy.at.x) / 8, row = (y - enemy.at.y) / 8;
#endif
    if (x < enemy.at.x || y < enemy.at.y || column >= enemy.columns || row >= enemy.rows)
        return 0;
    u32 cell = row * enemy.columns + column;
    draw_cell(&enemy, cell, code_of_cell(&enemy, cell), x, y, window, fresh);
    return 1;
}

/* The columns of the box stay multiples of four. */
static void widen(struct Box *box, int x, int y, int size)
{
    if (x < box->x0)
        box->x0 = x & ~3;
    if (y < box->y0)
        box->y0 = y < 0 ? 0 : y;
    if (x + size > box->x1)
        box->x1 = (x + size + 3) & ~3;
    if (y + size > box->y1)
        box->y1 = y + size;
}

void draw_changed_cells(u32 place, struct Box *changed)
{
    static const struct Box window = {0, 0, SCREEN_W, PARTY_END};
    struct Drawn *drawn = DRAWN(place);
    struct Enemy enemy;
    int visible = is_visible(place);

    if (!drawn->kind || (visible && drawn->kind != ENEMY_RECORD(place)[KIND] + 1u))
        return;                                         /* he was never drawn: the game will put a new picture together */
    if (lives_in_background(drawn->kind - 1)) {
        renew_in_background(drawn->kind - 1, visible, changed);
        return;
    }
    find_enemy(&enemy, place, drawn->kind - 1);
    u32 others = neighbours(place, &enemy), cells = enemy.columns * enemy.rows, row_ends = 0;
    int y = enemy.at.y - enemy.size;
    for (u32 cell = 0; cell < cells; cell++) {
        if (visible && !enemy.vanishes) {
            cell = IN_FAST_ROOM(next_changed)(enemy.map, enemy.tiles, drawn->cells, cell, cells);
            if (cell == cells)
                break;
        } else if (drawn->cells[cell] == NOTHING) {     /* what has vanished does not come back */
            continue;
        }
        while (cell >= row_ends)
            row_ends += enemy.columns, y += enemy.size;
        int x = enemy.at.x + ((int)cell - (int)row_ends + enemy.columns) * enemy.size;
        u32 code = visible ? code_of_cell(&enemy, cell) : NOTHING;
        if (code == drawn->cells[cell])
            continue;
        drawn->cells[cell] = code;
        if (x < 0 || x >= SCREEN_W || y <= -8)
            continue;
        widen(changed, x, y, enemy.size);
        if (!others && !enemy.vanishes && y >= 0 && y <= LINES_IN_VRAM - 8 && enemy.size == 8) {
            u32 at = (y * SCREEN_W + x) / 4;
            IN_FAST_ROOM(whole_cell)((u32 *)PAGE + at, BACKGROUND_LINE(0) + at, picture_of(&enemy, code), enemy.colours, enemy.map[cell]);
            continue;
        }
        int fresh = 1;
        for (u32 other = 0; others >> other && other < place; other++)
            if (others & 1 << other)
                fresh &= !draw_cell_of_other(other, x, y, &window, fresh);
        draw_cell(&enemy, cell, code, x, y, &window, fresh);
        for (u32 other = place + 1; others >> other; other++)
            if (others & 1 << other)
                draw_cell_of_other(other, x, y, &window, 0);
    }
}

/* ---- colours ---- */

/*
 * The original has two lines of colours for the enemies, C0 and D0 in the GBA version.  Bit 7 of an enemy's place says which one
 * is his.  Each enemy gets a copy of his own (ENEMY_LINE), and is drawn in it.
 */
#define BG_COLOURS ((volatile u16 *)0x05000000)
#define COLOURS_OF_KINDS ((const u16 (*)[16])0x08D4523C)
enum { WHITE_COLOUR = 0x0EEE, BLACK_DOT = 2 };

static const u16 *line_of_game(u32 place)
{
    return PALETTE + FIRST_ENEMY_LINE + (ENEMY_PLACE[place] >> 7) * 16;
}

#ifdef IGGLANOVA_TOO
/* The game sets the colours only of those that are there.  Igglanova's helpers come later. */
void colours_of_absent_enemies(void)
{
    for (u32 place = 0; place < ENEMY_COUNT && place < PLACES; place++) {
        u32 kind = ENEMY_RECORD(place)[KIND];
        if (*(const u16 *)ENEMY_RECORD(place) || kind >= KINDS)
            continue;
        for (u32 i = 0; i < 16; i++)
            PALETTE[FIRST_ENEMY_LINE + (ENEMY_PLACE[place] >> 7) * 16 + i] = PALETTE[ENEMY_LINE(place) + i] = COLOURS_OF_KINDS[kind][i];
    }
}
#endif

/* The game calls this when a new fight has begun, for each enemy; line: 12 or 13. */
void enemy_colours(u32 line, u32 kind)
{
    if (kind >= KINDS)
        return;
    for (u32 i = 0; i < 16; i++)
        PALETTE[line * 16 + i] = COLOURS_OF_KINDS[kind][i];
    for (u32 place = 0; place < (wide_kind() ? 1 : PLACES); place++)
        if (line_of_game(place) == PALETTE + line * 16)
            for (u32 i = 0; i < 16; i++)
                PALETTE[ENEMY_LINE(place) + i] = COLOURS_OF_KINDS[kind][i];
    if (FIGHT->white)
        for (u32 i = 1; i < 16; i++)
            PALETTE[ENEMY_LINE(0) + i] = 0x7FFF;
    if (is_zio(kind))
        zio_colours();
}

/* white: a bit for each enemy, and BACKGROUND_FLASHES */
void flash(u32 white)
{
    u32 changed = FIGHT->flashing ^ white, bright = gba_colour(WHITE_COLOUR);

    for (u32 place = 0; place < PLACES; place++)
        if (changed & 1 << place)
            for (u32 i = 1; i < 16; i++)
                PALETTE[ENEMY_LINE(place) + i] = !(white & 1 << place) ? line_of_game(place)[i] : i == BLACK_DOT ? 0 : bright;
#ifdef SMALL_FIELDS
    if (white & BACKGROUND_FLASHES)
        PALETTE[LINE_BACKGROUND + 15] = bright;         /* The Edge uses it: SLOT_OF_FLOW in battle_background.c */
#endif
    if (white & BACKGROUND_FLASHES)
        for (u32 i = 1; i <= 13; i++)
            PALETTE[LINE_BACKGROUND + i] = bright;
    else if (changed & BACKGROUND_FLASHES)
        background_colours();
    if (changed & BACKGROUND_FLASHES)
        wave_colours();
    FIGHT->flashing = white;
    FIGHT->new_colours |= changed;
}

static void show_line(u32 line)
{
    for (u32 i = 0; i < 16; i++)
        BG_COLOURS[line + i] = PALETTE[line + i];       /* not those of the sprites: effects have their own there */
}

/*
 * For some moves the game paints every colour of its battlefield in the same dark grey and darkens the screen around the enemy.
 * The box around him then stands out in that grey.  The original is black all over.
 */
static void black_for_grey(void)
{
    enum { GAMES_DARK_GREY = 0x1084 };

    for (u32 i = 1; i <= 13; i++)
        if (BG_COLOURS[LINE_BACKGROUND + i] != GAMES_DARK_GREY)
            return;
    for (u32 i = 1; i <= 13; i++)
        BG_COLOURS[LINE_BACKGROUND + i] = 0;        /* the buffer keeps the battlefield for afterwards */
#ifdef SMALL_FIELDS
    BG_COLOURS[LINE_BACKGROUND + 15] = 0;
#endif
}

/* Called at the end of each picture, before the next one begins. */
void show_colours(void)
{
    if (!FIGHT_IS_OURS || !PALETTE_IS_READY || !FIGHT->background)
        return;
    black_for_grey();
    next_beam();
    next_wave();
    if (is_zio(wide_kind()))
        next_zio_colours();
#ifndef MIXED_BATTLES                                   /* there all moves are those of the GBA version */
    next_destruct_colours();
#endif
    u32 changed = FIGHT->new_colours | (next_background_colours() ? BACKGROUND_FLASHES : 0);

    if (!changed)
        return;
    FIGHT->new_colours = 0;
    for (u32 place = 0; place < (wide_kind() ? 1 : PLACES); place++)
        if (changed & 1 << place)
            show_line(ENEMY_LINE(place));
    if (changed & BACKGROUND_FLASHES)
        show_line(LINE_BACKGROUND);
}

/*
 * One frame after a hit.  As in the original an enemy turns white in seven of fourteen frames, and a critical hit does the same
 * to the background.  If several are hit, each one begins eight frames after the one before.  Bosses do not flash.
 */
#define HITS (*(const volatile u8 *)0x0202914A)         /* bits 0-3: who is hit; 4-7: and it is critical */
enum { NOT_FLASHING = 0xC0B6, FIRST_HIT = 17, NEXT_HIT = 8, FLASH_TIME = 14 };

static int is_boss(u32 kind)
{
    u32 a = NOT_FLASHING, entry;
    while ((entry = byte_at(a++)) != 0)
        if (entry == kind)
            return 1;
    return 0;
}

void hit_tick(const u8 *enemies, u32 all, u32 target, u32 time)
{
    u32 white = 0, start = FIRST_HIT;

    for (u32 place = 0; place < ENEMY_COUNT && place < PLACES; place++, enemies += 62) {
        if (!*(const u16 *)enemies || !(all || place == target))
            continue;
        u32 since = time - start;
        start += NEXT_HIT;
        if (HITS & 1 << place && !is_boss(enemies[KIND]) && since < FLASH_TIME && (FLASH_TIME - since) & 2) {
            white |= 1 << place;
            if (since && HITS & 0x10 << place)
                white |= BACKGROUND_FLASHES;
        }
    }
    if (white != FIGHT->flashing)
        flash(white);
}

/* ---- */

void prepare_enemies(void)
{
    for (u32 place = 0; place < PLACES; place++)
        DRAWN(place)->kind = 0;
    FIGHT->flashing = FIGHT->new_colours = 0;
    FIGHT->destruct = 0;
}
