/* battle_background.c - the background of a fight, from the original's tiles.  battlefields.h says which lines of it we show. */
#include "battle.h"
#include "battlefields.h"

/* The original's list of battlefields: for each one the addresses of its tiles, its map, and its colours 1 to 13. */
enum { BACKGROUNDS = 0x6ED4, NUMBER_OF_BACKGROUNDS = 32, BACKGROUND_SIZE = 12, NUMBER_OF_COLOURS = 13 };
enum { MAP_COLUMNS = 64, WIDE_COLUMNS = 40, SECOND_COLOURS = 0x2000 };
enum { ENIGMA, PLAIN, KOSINSKI };                       /* how a map is packed */

/* Another list says which of them change their colours: water, the lights of machines, the sky of the last battle. */
enum { ANIMATIONS = 0x6E48, STILL = 0, WATER = 1, LIGHTS = 2, LAST_BATTLE = 3 };
/* Where the changing colours are, and which of the 13 they are. */
enum { WATER_TIMES = 0x36019, WATER_COLOURS = 0x36022, NEXT_WATER = 0x40, WATER_STEPS = 8, FIRST_WATER = 2, LAST_WATER = 5 };
enum { LIGHT_COLOURS = 0x364D2, LIGHT_STEPS = 6, LIGHT_TIME = 8, FIRST_LIGHT = 12 };

struct Field { u32 tiles, map, colours; u8 packing, changes; };

/* The widest enemies have battlefields of their own; those of the Profound Darkness show its lower half. */
static const struct { u8 kind; struct Field field; } WIDE_FIELDS[] = {
    {DARK_FORCE,             {0x236F80, 0x23789A, 0x7360, ENIGMA, LIGHTS}},
    {DARK_FORCE + 1,         {0x26D426, 0x26ED92, 0x720E, ENIGMA, STILL}},
    {DARK_FORCE + 2,         {0x262A6A, 0x263FE6, 0xBC84, ENIGMA, STILL}},      /* the beach, but its water stands still under a grey sky */
    {PROFOUND_DARKNESS,      {0x22EDD6, 0x22F82C, 0, KOSINSKI, LAST_BATTLE}},
    {PROFOUND_DARKNESS + 1,  {0x22B392, 0x22BF98, 0, PLAIN, LAST_BATTLE}},
    {PROFOUND_DARKNESS + 2,  {0x2274B2, 0x228334, 0, PLAIN, LAST_BATTLE}},
    {ZIO,                    {0x21D656, 0x21E656, 0x3438C, ENIGMA, STILL}},
    {ZIO_AGAIN,              {0x21D656, 0x21E656, 0x3438C, ENIGMA, STILL}},
    {ZIO_IN_THE_STORY,       {0x21D656, 0x21E656, 0x3438C, ENIGMA, STILL}},
};

static struct Field find_field(u32 number)
{
    u32 kind = wide_kind(), record = BACKGROUNDS + BACKGROUND_SIZE * number;

    for (u32 i = 0; kind && i < sizeof WIDE_FIELDS / sizeof *WIDE_FIELDS; i++)
        if (WIDE_FIELDS[i].kind == kind)
            return WIDE_FIELDS[i].field;
    return (struct Field){long_at(record), long_at(record + 4), long_at(record + 8), ENIGMA, byte_at(ANIMATIONS + number)};
}

/* What FIGHT->background says when this battlefield is unpacked.  Never 0. */
static u32 name_of_field(u32 number) { return (number + 1) | wide_kind() << 8; }
static u32 number_of_field(void)     { return (FIGHT->background & 0xFF) - 1; }

/* ---- unpacking ---- */

/* Needed only while unpacking. */
#define TILES ((u32 *)0x0203B000)
#define MAP   ((u16 *)0x0203E000)
#define TILE_CODES ((u16 *)0x0203EC00)
enum { MOST_TILES = 384, MOST_CELLS_OF_MAP = 1536 };

/* The game's small backgrounds, which are not there any more.  It calls a routine for "so many bytes from this address"; ours
 * finds out which battlefield and which part of it is meant. */
#define SMALL_PICTURES ((const u8 *)0x08BA815C)
enum { PICTURE_SIZE = SCREEN_W * SCREEN_H };
#define GAME_COPY ((void (*)(const u8 *, u8 *, u32))0x08AD82B4)

/* Kosinski: bits say whether the next byte stands for itself or for some bytes that were there before. */
static void unpack_kosinski(u32 a, u8 *to)              /* to: words of the 68000, written so that we can read them */
{
    u32 bits = 0, count = 0, at = 0;
#define NEXT_WORD_IF_EMPTY() do { if (!count) bits = byte_at(a) | byte_at(a + 1) << 8, a += 2, count = 16; } while (0)
#define TAKE(bit) do { bit = bits & 1; bits >>= 1; count--; NEXT_WORD_IF_EMPTY(); } while (0)
    NEXT_WORD_IF_EMPTY();
    for (;;) {
        u32 bit, length;
        int back;
        TAKE(bit);
        if (bit) {
            to[at++ ^ 1] = byte_at(a++);
            continue;
        }
        TAKE(bit);
        if (bit) {
            u32 low = byte_at(a++), high = byte_at(a++);
            back = (int)((high << 5 & 0x1F00) | low) - 0x2000;
            length = (high & 7) + 2;
            if (length == 2) {
                length = byte_at(a++) + 1;
                if (length == 1)
                    return;
                if (length == 2)
                    continue;
            }
        } else {
            TAKE(bit);
            length = 2 * bit;
            TAKE(bit);
            length += bit + 2;
            back = (int)byte_at(a++) - 0x100;
        }
        for (; length--; at++)
            to[at ^ 1] = to[(at + back) ^ 1];
    }
}

static void unpack_map(const struct Field *field)
{
    if (field->packing == ENIGMA)
        get_map(field->map, 0, MAP, MOST_CELLS_OF_MAP);
    else if (field->packing == KOSINSKI)
        unpack_kosinski(field->map, (u8 *)MAP);
    else
        for (u32 i = 0; i < MOST_CELLS_OF_MAP; i++)
            MAP[i] = half_at(field->map + 2 * i);
}

/* The eight dots of a cell in line y of the original, four bits each, the left one in the lowest. */
static u32 dots_of_cell(u32 cell, u32 y)
{
    u32 dots = TILES[(cell & TILE_NUMBER) * 8 + (cell & UPSIDE_DOWN ? 7 - (y & 7) : y & 7)];
    if (cell & MIRRORED) {
        dots = (dots >> 4 & 0x0F0F0F0F) | (dots & 0x0F0F0F0F) << 4;
        dots = (dots >> 8 & 0x00FF00FF) | (dots & 0x00FF00FF) << 8;
        dots = dots >> 16 | dots << 16;
    }
    return dots;
}

/*
 * Colour 1 of the line is black in the game's own pictures, and the icons of the commands are drawn on that black.  Where the
 * battlefield has a real colour there, its dots use another one: the white of the game, or else the nearest of its own that
 * does not change.
 */
enum { COLOUR_WHITE_OF_THE_GAME = 14 };

static u32 slot_of_first_colour(const struct Field *field)
{
    u32 first, best = 2, least = ~0u;

    if (field->changes == LAST_BATTLE)
        return COLOUR_WHITE_OF_THE_GAME;                /* its first colour is white */
    first = half_at(field->colours);
    if (!first)
        return 1;                                       /* black already */
    if (first == 0x0EEE)
        return COLOUR_WHITE_OF_THE_GAME;
    for (u32 i = 2; i <= NUMBER_OF_COLOURS; i++) {
        if ((field->changes == WATER && i >= FIRST_WATER && i <= LAST_WATER) || (field->changes == LIGHTS && i >= FIRST_LIGHT))
            continue;
        u32 other = half_at(field->colours + 2 * (i - 1)), distance = 0;
        for (u32 part = 0; part < 12; part += 4) {
            int d = (int)(first >> part & 15) - (int)(other >> part & 15);
            distance += d < 0 ? -d : d;
        }
        if (distance < least)
            least = distance, best = i;
    }
    return best;
}

/* The dots that are 1 get another number: four of them at once, each in a byte of its own. */
static u32 without_ones(u32 four, u32 slot)
{
    u32 ones = ~((four ^ 0x01010101) + 0x7F7F7F7F) & 0x80808080;
    return four + (ones >> 7) * (slot - 1);
}

static void unpack_full_lines(u32 number)
{
    const u8 (*range)[2] = SHOWN_LINES[number];
    u32 y = (*range)[0];                                /* line of the original */

    for (u32 line = 0; line < LINES; line++) {
        u32 *to = BACKGROUND_LINE(line);
        const u16 *cell = MAP + (y >> 3) * MAP_COLUMNS + LEFT / 8;
        for (u32 column = 0; column < SCREEN_W / 8; column++, cell++) {
            u32 dots = dots_of_cell(*cell, y);
            for (int half = 0; half < 2; half++, dots >>= 16) {
                u32 four = dots & 0xFFFF;
                four = (four | four << 8) & 0x00FF00FF;
                *to++ = without_ones((four | four << 4) & 0x0F0F0F0F, FIGHT->first_slot) | LINE_BACKGROUND * 0x01010101u;
            }
        }
        if (y++ == (*range)[1])
            y = (*++range)[0];
    }
}

#ifdef SMALL_FIELDS
/*
 * A battlefield that stays as the GBA version has it, squeezed and packed.  Its colour numbers are those of a palette for all battlefields;
 * SMALL_FIELD_COLOURS says for each battlefield which number its 14 colours have there (fields.py).
 */
#define PICTURE_PLACES ((const u32 *)SMALL_PICTURES)
#define UNPACK_LINE ((void (*)(u32 *to, const u8 *from, const u8 *numbers))0x095F9B18)
#define NUMBERS_OF_FIELD ((const u8 (*)[14])SMALL_FIELD_COLOURS_AT)
static int stays_small(u32 number) { return !wide_kind() && (u32)SMALL_FIELDS >> number & 1; }

/*
 * The Edge.  Its 13 colours, black, blue and violet, flow through the picture: every two frames each one takes the next one's place.  (At full
 * size it has the bright colours of the last battle instead.)  All of them change, so the first one needs a number of its own that is
 * neither black nor the game's white: the last of the line.
 */
enum { FLOW_STEPS = NUMBER_OF_COLOURS, FLOW_TIME = 2, SLOT_OF_FLOW = 15 };
static int flows(const struct Field *field) { return field->changes == LAST_BATTLE && !wide_kind(); }

static void unpack_small_lines(u32 number)
{
    const u8 *picture = SMALL_PICTURES + PICTURE_PLACES[number], *shared = NUMBERS_OF_FIELD[number];
    u8 *own = (u8 *)TILES;                              /* for each number of the shared palette ours */
    u32 *buffer = TILES + 64;

    for (u32 i = 0; i < 64; i++)
        TILES[i] = 0;
    for (u32 i = NUMBER_OF_COLOURS; i; i--)
        own[shared[i]] = i == 1 ? FIGHT->first_slot : i;
    for (u32 line = 0; line < LINES; line++) {
        UNPACK_LINE(buffer, picture + ((const u16 *)picture)[line], own);
        copy_code(BACKGROUND_LINE(line), buffer, SCREEN_W / 4);
    }
}
#else
static int stays_small(u32 number) { (void)number; return 0; }
static void unpack_small_lines(u32 number) { (void)number; }
#endif

/* Three quarters of the whole picture: without every fourth dot, without every fourth line. */
static u32 without_every_fourth(u32 dots) { return (dots & 0xFFF) | (dots >> 4 & 0xFFF000); }

/* The sky of the last battle: the dots only say which column of the waves they are. */
static void fill_sky(void)
{
    u16 *to = (u16 *)BACKGROUND_LINE(0);                /* all of its lines stand one behind the other */
    for (u32 x = 0, column = 0; x < SCREEN_W; x += 2, column = column + 2 < WAVE_DOTS ? column + 2 : 0)
        FIGHT->sky_line[x / 2] = (LINE_WAVES + column) * 0x0101 + 0x0100;
    for (u32 line = 0; line < WAVE_LINES; line++)
        for (u32 i = 0; i < SCREEN_W / 2; i++)
            *to++ = FIGHT->sky_line[i];
}

static void unpack_wide_lines(int with_waves)
{
    if (with_waves)
        fill_sky();
    for (u32 line = with_waves ? WAVE_LINES : 0; line < LINES; line++) {
        u16 *to = (u16 *)BACKGROUND_LINE(line);
        u32 y = line + line / 3;
        const u16 *cell = MAP + (y >> 3) * MAP_COLUMNS;
        for (u32 column = 0; column < WIDE_COLUMNS; column++, cell++) {
            u32 dots = without_every_fourth(dots_of_cell(*cell, y));
            u32 colours = (*cell & SECOND_COLOURS ? ENEMY_LINE(0) : LINE_BACKGROUND) * 0x0101;
            for (int i = 0; i < 3; i++, dots >>= 8) {
                u32 two = (dots & 0x0F) | (dots & 0xF0) << 4;
                if (!(colours & 0xF0F0))                /* the battlefield's own line, not the enemy's */
                    two = without_ones(two, FIGHT->first_slot) & 0xFFFF;
                *to++ = two | colours;
            }
        }
    }
    if (with_waves)
        for (u32 row = 0; row < WAVE_ROWS; row++)
            for (u32 x = 0; x < WAVE_DOTS; x++) {
                u32 y = row + row / 3;
                u32 dots = without_every_fourth(dots_of_cell(MAP[(y >> 3) * MAP_COLUMNS + x / 6], y));
                u32 dot = dots >> x % 6 * 4 & 15;
                FIGHT->wave[row][x] = dot == 1 ? FIGHT->first_slot : dot;
            }
}

/* Whatever writes over the lines meets at least one of these dots. */
static u32 sum_of_samples(void)
{
    u32 sum = 0;
    for (u32 line = 0; line < LINES; line += 3)
        sum = (sum << 3 | sum >> 29) ^ BACKGROUND_LINE(line)[line * 7 % (SCREEN_W / 4)];
    return sum;
}

void unpack_background(u32 number)
{
    struct Field field = find_field(number);
    u32 tiles = half_at(field.tiles) & 0x7FFF, name = name_of_field(number);

    stop_waves();
    unpack_map(&field);
    get_tiles(field.tiles, tiles < MOST_TILES ? tiles : MOST_TILES, TILES, TILE_CODES);
    FIGHT->first_slot = slot_of_first_colour(&field);
#ifdef SMALL_FIELDS
    if (flows(&field) && stays_small(number))
        FIGHT->first_slot = SLOT_OF_FLOW;
#endif
    if (wide_kind())
        unpack_wide_lines(field.changes == LAST_BATTLE);
    else if (stays_small(number))
        unpack_small_lines(number);
    else
        unpack_full_lines(number);
    if (!FIGHT->background && wide_kind() == PROFOUND_DARKNESS)
        FIGHT->white = 7, FIGHT->party_is_away = 1;     /* until take_shape() has shown how it appears */
    if (!FIGHT->background && is_zio(wide_kind()))
        FIGHT->white = 7;
    FIGHT->background = name;
    FIGHT->samples = sum_of_samples();
    if (field.changes == LAST_BATTLE)
        prepare_waves();
}

/* ---- copying ---- */

static void copy_words(u32 *to, const u32 *from, u32 words)
{
    *(volatile u32 *)0x040000D4 = (u32)from;            /* DMA 3, 32 bits at a time */
    *(volatile u32 *)0x040000D8 = (u32)to;
    *(volatile u32 *)0x040000DC = 0x84000000 | words;
}

/* Copies one line of the background to the page: columns x to x + count - 1. */
static void copy_line(u8 *to, u32 line, u32 x, u32 count)
{
    if (line >= LINES) {                                /* below the picture of the original: black */
        while (count--)
            *to++ = LINE_BACKGROUND;
        return;
    }
    const u8 *from = (const u8 *)BACKGROUND_LINE(line) + x;
    if ((((u32)to | (u32)from | count) & 3) == 0) {
        copy_words((u32 *)to, (const u32 *)from, count / 4);
        return;
    }
    while (count--)
        *to++ = *from++;
}

static void draw_background(u8 *to, struct Box box)
{
    for (int y = box.y0; y < box.y1; y++, to += box.x1 - box.x0)
        copy_line(to, y, box.x0, box.x1 - box.x0);
}

/* All of it, for a new picture. */
static void fill_page(void)
{
    enum { WORDS = SCREEN_W / 4 };
    int status_stays = status_window_stays();
    u32 *to = (u32 *)PAGE;

    if (FIGHT->nothing_is_left) {
        *to = (LINE_BACKGROUND + FIGHT->first_slot) * 0x01010101u;  /* every word is copied from the one before */
        copy_words(to + 1, to, SCREEN_H * WORDS - 1);
        return;
    }
    copy_words(to, BACKGROUND_LINE(0), LINES_IN_VRAM * WORDS);          /* they stand one behind the other */
    copy_words(to + LINES_IN_VRAM * WORDS, BACKGROUND_LINE(LINES_IN_VRAM), ((status_stays ? PARTY_END : LINES) - LINES_IN_VRAM) * WORDS);
    if (status_stays)
        return;
    to += LINES * WORDS;                                /* below the picture of the original: black.  Every word is copied from the one before */
    *to = LINE_BACKGROUND * 0x01010101u;
    copy_words(to + 1, to, (SCREEN_H - LINES) * WORDS - 1);
}

/* The game wants so many bytes from there.  They may be some columns of a line, or whole lines. */
void background_copy(const u8 *from, u8 *to, u32 bytes)
{
    u32 place = from - SMALL_PICTURES, number = 0;

#ifdef MIXED_BATTLES
    if (place < NUMBER_OF_BACKGROUNDS * PICTURE_SIZE)
        choose_renderer();
    if (place >= NUMBER_OF_BACKGROUNDS * PICTURE_SIZE || !FIGHT_IS_OURS) {
#else
    if (place >= NUMBER_OF_BACKGROUNDS * PICTURE_SIZE) {
#endif
        GAME_COPY(from, to, bytes);
        return;
    }
    for (; place >= PICTURE_SIZE; place -= PICTURE_SIZE)
        number++;
#ifdef IGGLANOVA_TOO
    igglanova_like_others(number);
#endif
    int x = place % SCREEN_W, y = place / SCREEN_W;
    struct Box box = {x, y, x + bytes, y + 1};
    if (bytes >= SCREEN_W)
        box = (struct Box){0, y, SCREEN_W, y + bytes / SCREEN_W};
    if (FIGHT->background != name_of_field(number) || (bytes == PICTURE_SIZE && FIGHT->samples != sum_of_samples())) {
        prepare_fast_room();
        unpack_background(number);
        prepare_enemies();
        prepare_party();
    }
    if (bytes == PICTURE_SIZE && to == PAGE) {
        if (FIGHT->flashing)
            flash(0);
        fill_page();
        all_enemies_were_covered();
        FIGHT->party_comes_later = low_enemies_are_there();
        return;
    }
    draw_background(to, box);
    if (to == PAGE + place)
        background_was_drawn(box);
}

/*
 * For some effects the game unpacks a whole battlefield by itself.  Our code stands where some of the packed ones were, so
 * it must never do that for us: it would unpack rubbish beyond its line buffer, all over the memory.
 */
u32 packed_picture(const u8 *from, u8 *to)
{
    u32 place = from - SMALL_PICTURES;

#ifdef MIXED_BATTLES
    if (place < NUMBER_OF_BACKGROUNDS * PICTURE_SIZE)
        choose_renderer();
#endif
    if (place >= NUMBER_OF_BACKGROUNDS * PICTURE_SIZE || place % PICTURE_SIZE || !in_a_fight())
        return 0;
    background_copy(from, to ? to : (u8 *)0x0600A000, PICTURE_SIZE);
    return 1;
}

/* A part of the background on the page; the columns are multiples of four. */
void background_box(struct Box box)
{
    u8 *to = PAGE + box.y0 * SCREEN_W + box.x0;
    for (int y = box.y0; y < box.y1; y++, to += SCREEN_W)
        copy_line(to, y, box.x0, box.x1 - box.x0);
    background_was_drawn(box);
}

/* ---- colours ---- */


/*
 * The sky of the last battle.  Colours 3 to 8 are the waves: six neighbours in a row of 36 colours, in which black, green, black,
 * yellow, black, blue, violet, cyan and red follow each other.  Colours 9 to 11 are the stars: cyan, violet and yellow, brighter
 * and darker one after the other.  A step takes six frames.
 */
enum { LAST_BATTLE_STEPS = 36, LAST_BATTLE_TIME = 6, FIRST_WAVE = 3, LAST_WAVE = 8, LAST_STAR = 11 };

static u32 colour_of_last_battle(u32 number, u32 step)
{
    static const u16 hue[6] = {0x010, 0x011, 0x100, 0x101, 0x110, 0x001}, star[3] = {0x110, 0x101, 0x011};
    if (number == 1)
        return 0x0EEE;
    if (number >= FIRST_WAVE && number <= LAST_WAVE) {
        u32 at = (step + number - FIRST_WAVE) % LAST_BATTLE_STEPS, height = at % 6;
        return hue[at / 6] * 2 * (height > 3 ? 6 - height : height);
    }
    if (number > LAST_WAVE && number <= LAST_STAR) {
        u32 height = (step + 8 * (number - LAST_WAVE - 1)) % 12;
        return star[number - LAST_WAVE - 1] * 2 * (height > 6 ? 13 - height : 1 + height);
    }
    return 0;
}

/* So many steps of seven towards red. */
static u32 redder(u32 colour, u32 steps)
{
    u32 red = (colour & 15) + 2 * steps, result = red < 14 ? red : 14;
    for (u32 part = 4; part < 12; part += 4)
        if ((colour >> part & 15) > 2 * steps)
            result |= ((colour >> part & 15) - 2 * steps) << part;
    return result;
}

u32 at_least(u32 colour, u32 white)
{
    for (u32 part = 0; part < 12; part += 4)
        if ((colour >> part & 15) < 2 * white)
            colour = (colour & ~(15 << part)) | 2 * white << part;
    return colour;
}

static u32 colour_now(const struct Field *field, u32 number)            /* 0 to 13, in the original's form */
{
    u32 step = FIGHT->step, at = field->colours + 2 * (number - 1);

#ifdef SMALL_FIELDS
    if (number && flows(field) && stays_small(number_of_field()))
        return half_at(field->colours + 2 * ((number - 1 + step) % FLOW_STEPS));
#endif
    if (field->changes == LAST_BATTLE)
        return colour_of_last_battle(number, step);
    if (!number)
        return 0;
    if (field->changes == WATER && number >= FIRST_WATER && number <= LAST_WATER)
        at = WATER_COLOURS + NEXT_WATER * (number - FIRST_WATER) + 2 * step;
    else if (field->changes == LIGHTS && number >= FIRST_LIGHT)
        at = LIGHT_COLOURS + 2 * (LIGHT_STEPS * (number - FIRST_LIGHT) + step);
    return half_at(at);
}

void background_colours(void)
{
    struct Field field = find_field(number_of_field());

    PALETTE[0] = 0;         /* The game leaves it magenta; when a move shakes the picture, one line at the top showed that */
    for (u32 i = 0; i <= NUMBER_OF_COLOURS; i++) {
        u32 colour = colour_now(&field, i);
        if (i && FIGHT->red)
            colour = redder(colour, FIGHT->red);
        PALETTE[LINE_BACKGROUND + i] = i == 1 && FIGHT->first_slot != 1 ? 0 : gba_colour(at_least(colour, FIGHT->white));
#ifdef SMALL_FIELDS
        if (i == 1 && FIGHT->first_slot == SLOT_OF_FLOW)
            PALETTE[LINE_BACKGROUND + SLOT_OF_FLOW] = gba_colour(at_least(colour, FIGHT->white));
#endif
    }
    if (field.changes == LAST_BATTLE)
        wave_colours();
}

/* The Profound Darkness lives in the background and moves there; before and after we draw it, it says so. */
void before_a_change(void)
{
    if (FIGHT->samples != sum_of_samples())
        FIGHT->background = 0;                          /* somebody else has written over the lines: they have to be unpacked again */
}

void after_a_change(void) { FIGHT->samples = sum_of_samples(); }

/* One frame later.  Returns 1 if there are new colours. */
int next_background_colours(void)
{
    struct Field field = find_field(number_of_field());
    u32 kind = field.changes, steps = kind == WATER ? WATER_STEPS : kind == LIGHTS ? LIGHT_STEPS : LAST_BATTLE_STEPS;

#ifdef SMALL_FIELDS
    if (flows(&field) && stays_small(number_of_field())) {
        steps = FLOW_STEPS;
        if (++FIGHT->time < FLOW_TIME)
            return 0;
    } else
#endif
    if (kind == STILL || ++FIGHT->time < (kind == WATER ? byte_at(WATER_TIMES + FIGHT->step) : kind == LIGHTS ? LIGHT_TIME : LAST_BATTLE_TIME))
        return 0;
    FIGHT->time = 0;
    if (++FIGHT->step >= steps)
        FIGHT->step = 0;
    if (FIGHT->flashing & BACKGROUND_FLASHES)           /* it gets them afterwards */
        return 0;
    background_colours();
    return 1;
}

/* The game has set the colours of a new fight; ours come after them. */
void battle_colours(void)
{
#ifdef MIXED_BATTLES
    if (!FIGHT_IS_OURS)
        return;
#endif
#ifdef IGGLANOVA_TOO
    colours_of_absent_enemies();
#endif
    FIGHT->new_colours = 0;
    background_colours();
}

#ifdef MIXED_BATTLES
/*
 * The game changes the colours of water and lamps in its own battlefields.  In our fights next_background_colours() does that; so there
 * the game hears the number of a battlefield that never changes.  Its question for the number goes through here.
 */
u32 battlefield_with_colours(u32 (*number_of_the_game)(void))
{
    u32 number = number_of_the_game();
    return FIGHT_IS_OURS ? 0 : number;                  /* 0: Motavia's desert */
}
#endif
