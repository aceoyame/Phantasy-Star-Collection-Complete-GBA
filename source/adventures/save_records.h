/* save_records.h - what a save of a text adventure contains, and where it is kept.
 *
 * The games never had saves.  Everything they remember is in two places of the 68000's work memory: a table of objects (rooms,
 * fixed things, items, people) and a handful of numbers.  When a game starts, it unpacks the table from its ROM.  A record
 * therefore only holds what differs from a fresh game, which fits into 248 bytes for all eight.
 *
 * Portable: save_menu.h provides
 *     RAM16(offset)          a 16 bit number of the 68000's work memory (assignable)
 *     SAVE(offset)           address of a byte in the save memory
 *     save_copy(to, from, n) copies bytes to or from the save memory
 */
#ifndef SAVE_RECORDS_H
#define SAVE_RECORDS_H

#define BLOCKS      11                        /* the save memory, see below */
#define BLOCK_SIZE  256
#define BLOCK(n)    (0x7400 + (n) * BLOCK_SIZE)
#define RECORD_ROOM (BLOCK_SIZE - 8)          /* a block without its header */

/* ---- the games ---------------------------------------------------------------------------------------------------- */

enum { ROOMS, FIXED, ITEMS, PEOPLE, SECTIONS };       /* the four sections of the packed table, in this order */

struct Game {
    u16 packed[SECTIONS];                     /* where each section stands in the ROM of the game */
    u8 count[SECTIONS];
    u16 enter_room;                           /* 68000 routine that announces a room */
    u8 total, unused;                         /* number of all objects */
};

/* Checked: unpacking with these numbers gives the memory of a fresh game in all eight. */
static const struct Game games[8] = {
    { { 0x5a14, 0x5bfa, 0x5dbe, 0x5e6a }, { 59, 54, 18, 5 }, 0x1640, 136, 0 },      /* Anne */
    { { 0x4d22, 0x4eb8, 0x502a, 0x50f8 }, { 51, 43, 22, 6 }, 0x15fc, 122, 0 },      /* Rudger */
    { { 0x59b2, 0x5b76, 0x5da0, 0x5e36 }, { 55, 65, 16, 6 }, 0x1646, 142, 0 },      /* Kinds */
    { { 0x4f8e, 0x51cc, 0x535a, 0x53f8 }, { 71, 48, 16, 5 }, 0x1606, 140, 0 },      /* Shilka */
    { { 0x5a00, 0x5bc0, 0x5dd6, 0x5e58 }, { 56, 62, 13, 5 }, 0x14a0, 136, 0 },      /* Amia */
    { { 0x5eba, 0x603e, 0x62f4, 0x637a }, { 52, 82, 13, 5 }, 0x1572, 152, 0 },      /* Huey */
    { { 0x5d3a, 0x5ec6, 0x5ff8, 0x6094 }, { 51, 35, 17, 6 }, 0x15e2, 109, 0 },      /* Eusis */
    { { 0x71ee, 0x7364, 0x75a4, 0x7600 }, { 47, 67, 9, 4 }, 0x1550, 127, 0 },       /* Nei */
};

/* The table in work memory: objects of 13 numbers (26 bytes), the first one is number 1. */
#define OBJECT(n) (0xAC00 + 26 * (n))

enum {
    NUMBER = 0,
    SECTION = 1,
    PLACE = 2,                                /* room in which it is; CARRIED, or 0 = gone */
    NAME = 3,
    SEEN = 8,                                 /* how often the text was shown; the games only ask whether it is 0 */
    FIELDS = 13,
    CARRIED = 0x8000
};

/* the numbers outside the table: room, HP, Meseta, attack points, last direction, last item taken, picture of the hero, two
 * counters of events */
static const u16 state_numbers[9] = { 0xBF94, 0xC00C, 0xC00E, 0xC010, 0xC01C, 0xC02A, 0xC034, 0xC046, 0xC04A };
#define STATE_NUMBERS 9

/* ---- unpacking the table of a fresh game, object by object -------------------------------------------------------- */

#define RAM8BE(offset) ((RAM16((offset) & ~1) >> (((offset) & 1) ? 0 : 8)) & 255)

struct Unpacker {
    const struct Game *game;
    u16 at;                                   /* place in the packed table */
    u8 section, left;                         /* objects left in this section */
    u16 number;                               /* number of the next object */
};

static void first_object(struct Unpacker *u, const struct Game *game)
{
    u->game = game;
    u->section = 0;
    u->left = game->count[0];
    u->at = game->packed[0];
    u->number = 1;
}

/* Unpacks the next object just as the games do.  Returns 0 after the last one.  Fields that the packed form leaves out are 0. */
static int next_object(struct Unpacker *u, u16 *object)
{
    u32 at, flags, k;

    while (!u->left) {
        if (++u->section > PEOPLE)
            return 0;
        u->left = u->game->count[u->section];
        u->at = u->game->packed[u->section];
    }
    u->left--;
    at = u->at;
    for (k = 0; k < FIELDS; k++)
        object[k] = 0;
    object[NUMBER] = u->number++;
    object[SECTION] = u->section;

    if (u->section == ROOMS) {
        flags = RAM8BE(at);
        at++;
        for (k = 0; k < 6; k++, flags <<= 1)              /* exits in six directions, only those that exist */
            if (flags & 0x80) {
                object[10 + (k >> 1)] |= RAM8BE(at) << ((k & 1) ? 0 : 8);
                at++;
            }
        at += at & 1;
        object[NAME] = RAM16(at);
        object[5] = RAM16(at + 2);
        at += 4;
        if (flags & 0x80) {
            object[4] = RAM16(at);
            at += 2;
        }
        if (flags & 0x40)
            object[6] = 1;
    } else if (u->section == FIXED) {
        flags = RAM16(at);
        object[PLACE] = RAM16(at + 2);
        object[NAME] = RAM16(at + 4);
        object[5] = RAM16(at + 6);
        at += 8;
        if (flags & 0x8000) {
            object[10] = RAM16(at);
            at += 2;
        }
        if (flags & 0x4000) {
            object[4] = RAM16(at);
            at += 2;
        }
    } else if (u->section == ITEMS) {
        flags = RAM8BE(at);
        object[PLACE] = RAM8BE(at + 1);
        object[NAME] = RAM16(at + 2);
        object[5] = RAM16(at + 4);
        object[7] = RAM16(at + 6);
        at += 8;
        if (flags & 0x80) {
            object[4] = RAM16(at);
            at += 2;
        }
        if (flags & 0x40) {
            object[6] = RAM16(at);
            at += 2;
        }
        if (flags & 0x20) {
            object[11] = RAM16(at);
            at += 2;
        }
        if (flags & 0x10) {
            object[12] = RAM16(at);
            at += 2;
        }
        if (flags & 0x08)
            object[10] = 1;
    } else {
        object[PLACE] = RAM16(at);
        object[NAME] = RAM16(at + 2);
        object[5] = RAM16(at + 4);
        object[6] = RAM16(at + 6);
        object[7] = RAM16(at + 8);
        object[8] = RAM16(at + 10);
        object[10] = RAM16(at + 12);
        object[11] = RAM16(at + 14);
        object[12] = RAM16(at + 16);
        at += 18;
    }
    u->at = at;
    return 1;
}

/* ---- a game <-> the contents of a record --------------------------------------------------------------------------
 *
 *     the state numbers, high byte first
 *     one bit per object: it has been seen
 *     one bit per object: it is somewhere else than in a fresh game
 *     for each object with the second bit: its place, FF = carried
 *     every other change: object, field (+10h: the value is 1, +20h: the value is 0, else the value follows)
 *     0
 */
enum { SAME, MOVED, NOW_SEEN, OTHER };

enum { VALUE_IS_1 = 0x10, VALUE_IS_0 = 0x20 };

static int kind_of_change(const u16 *fresh, u32 field, u32 value)
{
    if (value == fresh[field])
        return SAME;
    if (field == PLACE && (value == CARRIED || value < 0xFF))
        return MOVED;
    if (field == SEEN && fresh[SECTION] < PEOPLE && !fresh[SEEN])
        return NOW_SEEN;
    return OTHER;
}

/* Writes the contents of a record.  Returns the length, 0 if they do not fit. */
static u32 encode_game(u32 id, u8 *out)
{
    const struct Game *game = &games[id];
    u32 bitmap = (game->total + 8) >> 3, n = 0, i, field, pass;
    struct Unpacker u;
    u16 fresh[FIELDS];

    for (i = 0; i < STATE_NUMBERS; i++) {
        u32 value = RAM16(state_numbers[i]);
        out[n++] = value >> 8;
        out[n++] = value;
    }
    u8 *seen = out + n, *moved = seen + bitmap;
    for (i = 0; i < 2 * bitmap; i++)
        out[n++] = 0;

    for (pass = 0; pass < 2; pass++) {                    /* first the bits and places, then the other changes */
        first_object(&u, game);
        while (next_object(&u, fresh)) {
            u32 number = fresh[NUMBER], object = OBJECT(number);
            for (field = 0; field < FIELDS; field++) {
                u32 value = RAM16(object + 2 * field), kind = kind_of_change(fresh, field, value);
                if (!kind)
                    continue;
                if (n > RECORD_ROOM - 6)
                    return 0;
                if (kind == OTHER) {
                    if (pass) {
                        u32 shortcut = value == 1 ? VALUE_IS_1 : value == 0 ? VALUE_IS_0 : 0;
                        out[n++] = number;
                        out[n++] = field | shortcut;
                        if (!shortcut) {
                            out[n++] = value >> 8;
                            out[n++] = value;
                        }
                    }
                } else if (!pass) {
                    if (kind == NOW_SEEN)
                        seen[number >> 3] |= 1 << (number & 7);
                    else {
                        moved[number >> 3] |= 1 << (number & 7);
                        out[n++] = value == CARRIED ? 0xFF : value;
                    }
                }
            }
        }
    }
    out[n++] = 0;
    return n;
}

/* Validate the entire variable-length stream before any RAM is changed.
 * The encoder writes state words, two bitmaps, one byte per moved object,
 * then bounded field updates terminated by a final zero. */
static int payload_valid(u32 id, const u8 *in, u32 length)
{
    if (id >= sizeof games / sizeof games[0] || length > RECORD_ROOM)
        return 0;
    const struct Game *game = &games[id];
    u32 bitmap = (game->total + 8) >> 3, pos = 2 * STATE_NUMBERS + 2 * bitmap;
    if (length <= pos)
        return 0;
    /* The room word is later used as an object index by the load menu. */
    u32 room = (u32)in[0] << 8 | in[1];
    if (!room || room > game->count[ROOMS])
        return 0;
    const u8 *moved = in + 2 * STATE_NUMBERS + bitmap;
    for (u32 i = 1; i <= game->total; i++)
        if (moved[i >> 3] & (1u << (i & 7))) {
            if (pos == length)
                return 0;
            pos++;
        }
    while (pos < length) {
        u32 object = in[pos++];
        if (!object)
            return pos == length;
        if (object > game->total || pos == length)
            return 0;
        u32 field = in[pos++], flags = field & ~15u;
        if ((field & 15) >= FIELDS || (flags && flags != VALUE_IS_1 && flags != VALUE_IS_0))
            return 0;
        if (!flags) {
            if (length - pos < 2)
                return 0;
            pos += 2;
        }
    }
    return 0;
}

/* Puts a validated record into the running game. */
static int decode_game(u32 id, const u8 *in, u32 length)
{
    if (!payload_valid(id, in, length))
        return 0;
    const struct Game *game = &games[id];
    u32 bitmap = (game->total + 8) >> 3, i, field;
    struct Unpacker u;
    u16 object[FIELDS];

    for (i = 0; i < STATE_NUMBERS; i++, in += 2)
        RAM16(state_numbers[i]) = in[0] << 8 | in[1];
    const u8 *seen = in, *moved = seen + bitmap;
    in = moved + bitmap;

    first_object(&u, game);
    while (next_object(&u, object)) {
        u32 number = object[NUMBER], bit = 1 << (number & 7);
        if (seen[number >> 3] & bit)
            object[SEEN] = 1;
        if (moved[number >> 3] & bit) {
            object[PLACE] = *in == 0xFF ? CARRIED : *in;
            in++;
        }
        for (field = 0; field < FIELDS; field++)
            RAM16(OBJECT(number) + 2 * field) = object[field];
    }
    while ((i = *in++) != 0) {
        u32 what = *in++, value = 1;
        if (what & VALUE_IS_0)
            value = 0;
        else if (!(what & VALUE_IS_1)) {
            value = in[0] << 8 | in[1];
            in += 2;
        }
        RAM16(OBJECT(i) + 2 * (what & 15)) = value;
    }
    return 1;
}

/* ---- the save memory ----------------------------------------------------------------------------------------------
 *
 * 11 blocks of 256 bytes at 7400-7EFF.  Eight games need at most eight of them.  With the others every save can be written
 * beside the old one, checked, and only then made valid: a loss of power never costs more than the newest save.
 */
enum {
    MARK = 0,                                 /* 'T'; written last */
    WHOSE = 1,                                /* version << 4 | game */
    AGE = 2,                                  /* counts up with every save of the game */
    LENGTH = 3,                               /* bytes behind the header */
    CRC = 4,                                  /* CRC-16, high byte first */
    OBJECTS = 6,                              /* number of objects of the game */
    SUM = 7,                                  /* a second checksum of another kind */
    HEADER = 8
};

enum { NO_SAVE, SAVE_OK, SAVE_DAMAGED };

/* CRC-16/CCITT in the low 16 bits, above it a sum with factor 31, over all bytes except the mark and the checksums */
static u32 checksums(const u8 *block)
{
    u32 crc = 0xFFFF, sum = 0x5A, i, k, n = block[LENGTH];

    for (i = 1; i < HEADER + n; i++) {
        if (i == CRC || i == CRC + 1 || i == SUM)
            continue;
        sum = sum * 31 + block[i];
        crc ^= block[i] << 8;
        for (k = 0; k < 8; k++)
            crc = crc & 0x8000 ? (crc << 1 ^ 0x1021) & 0xFFFF : crc << 1;
    }
    return crc | (sum & 255) << 16;
}

static int is_valid(const u8 *block, u32 id)
{
    return id < sizeof games / sizeof games[0] &&
           block[MARK] == 'T' && block[WHOSE] == (0x10 | id) && block[LENGTH] <= RECORD_ROOM && block[OBJECTS] == games[id].total &&
           checksums(block) == (u32)(block[SUM] << 16 | block[CRC] << 8 | block[CRC + 1]) &&
           payload_valid(id, block + HEADER, block[LENGTH]);
}

/* Finds the newest valid block of a game and copies it to buffer.  Returns its number or -1.
 *     state    NO_SAVE, SAVE_OK or SAVE_DAMAGED
 *     spare    a block that no valid save needs */
static int find_save(u32 id, u8 *buffer, int *state, int *spare)
{
    int best = -1, i;
    u32 newest = 0, damaged = 0;
    u8 owner[BLOCKS], age[BLOCKS];

    *spare = -1;
    for (i = 0; i < BLOCKS; i++) {
        owner[i] = 0xFF;
        save_copy(buffer, SAVE(BLOCK(i)), BLOCK_SIZE);
        if (buffer[MARK] == 'T' && (buffer[WHOSE] >> 4) == 1 && (buffer[WHOSE] & 15) < 8) {
            u32 game = buffer[WHOSE] & 15;
            if (is_valid(buffer, game)) {
                owner[i] = game;
                age[i] = buffer[AGE];
            } else if (game == id)
                damaged = 1;
        }
    }
    for (i = 0; i < BLOCKS; i++)
        if (owner[i] == id && (best < 0 || (s8)(age[i] - newest) > 0)) {
            best = i;
            newest = age[i];
        }
    for (i = 0; i < BLOCKS && *spare < 0; i++) {          /* spare: not valid, or there is a newer one of the same game */
        int k, unused = owner[i] == 0xFF;
        for (k = 0; k < BLOCKS && !unused; k++)
            if (k != i && owner[k] == owner[i] && ((s8)(age[k] - age[i]) > 0 || (age[k] == age[i] && k < i)))
                unused = 1;
        if (unused && i != best)
            *spare = i;
    }
    if (best >= 0) {
        save_copy(buffer, SAVE(BLOCK(best)), BLOCK_SIZE);
        if (!is_valid(buffer, id)) {
            best = -1;
            damaged = 1;
        }
    }
    *state = best >= 0 ? SAVE_OK : damaged ? SAVE_DAMAGED : NO_SAVE;
    return best;
}

static void save_byte(u32 offset, u32 value)
{
    u8 byte = value;

    save_copy(SAVE(offset), &byte, 1);
}

/* Saves the running game.  buffer: 256 bytes of work space.  Returns 1 when the new save has been read back and is good. */
static int store_game(u32 id, u8 *buffer)
{
    if (id >= sizeof games / sizeof games[0])
        return 0;
    int state, spare, old = find_save(id, buffer, &state, &spare);
    u32 age = old >= 0 ? buffer[AGE] + 1 : 1, length, i, at;

    if (spare < 0)
        return 0;
    length = encode_game(id, buffer + HEADER);
    if (!length || !payload_valid(id, buffer + HEADER, length))
        return 0;
    for (i = HEADER + length; i < BLOCK_SIZE; i++)
        buffer[i] = 0;
    buffer[MARK] = 0;
    buffer[WHOSE] = 0x10 | id;
    buffer[AGE] = age;
    buffer[LENGTH] = length;
    buffer[OBJECTS] = games[id].total;
    i = checksums(buffer);
    buffer[CRC] = i >> 8;
    buffer[CRC + 1] = i;
    buffer[SUM] = i >> 16;

    at = BLOCK(spare);
    save_byte(at, 0);
    u8 mark;
    save_copy(&mark, SAVE(at), 1);
    if (mark != 0)
        return 0;
    save_copy(SAVE(at + 1), buffer + 1, BLOCK_SIZE - 1);
    save_copy(buffer, SAVE(at), BLOCK_SIZE);              /* read back and check before it counts */
    if (buffer[MARK] != 0 || buffer[AGE] != (u8)age || buffer[LENGTH] != length ||
        (u32)(buffer[SUM] << 16 | buffer[CRC] << 8 | buffer[CRC + 1]) != i)
        return 0;
    buffer[MARK] = 'T';
    if (!is_valid(buffer, id))
        return 0;
    save_byte(at, 'T');
    /* The media, not the RAM copy, must contain a valid committed record.
     * Do not retire the previous record until that is proven. */
    save_copy(buffer, SAVE(at), BLOCK_SIZE);
    if (buffer[AGE] != (u8)age || buffer[LENGTH] != length ||
        (u32)(buffer[SUM] << 16 | buffer[CRC] << 8 | buffer[CRC + 1]) != i || !is_valid(buffer, id))
        return 0;
    if (find_save(id, buffer, &state, &spare) != (int)((at - BLOCK(0)) / BLOCK_SIZE) || buffer[AGE] != (u8)age)
        return 0;
    if (old >= 0)
        save_byte(BLOCK(old), 0);
    return 1;
}

/* Verify duplicate and damaged copies have been erased before the latest. */
static int erase_saves(u32 id, u8 *buffer)
{
    if (id >= sizeof games / sizeof games[0])
        return 0;
    int state, spare, best = find_save(id, buffer, &state, &spare);
    for (int i = 0; i <= BLOCKS; i++) {
        int slot = i == BLOCKS ? best : i;
        if (slot < 0 || (i < BLOCKS && slot == best))
            continue;
        save_copy(buffer, SAVE(BLOCK(slot)), 2);
        if (buffer[MARK] == 'T' && buffer[WHOSE] == (0x10 | id)) {
            save_byte(BLOCK(slot), 0);
            save_copy(buffer, SAVE(BLOCK(slot)), 1);
            if (buffer[MARK] != 0)
                return 0;
        }
    }
    return 1;
}

#endif
