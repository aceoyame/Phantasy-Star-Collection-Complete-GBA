/*
 * unpack.c - the two packed forms of the original's pictures: tiles ("Nemesis") and maps of tiles ("Enigma").
 */
#include "original.h"

enum { TILE_CODE_WORDS = 80, MAP_CODE_WORDS = 160 };
extern const u32 tile_code[], map_code[];               /* link.ld */

struct Bits { const u16 *from; u32 bits; int count; };  /* the next bits stand at the top; count: how many are in hand */

static inline u32 take(struct Bits *b, int n)           /* n: 1 to 16 */
{
    if (b->count < n) {
        b->bits |= (u32)*b->from-- << (16 - b->count);
        b->count += 16;
    }
    u32 value = b->bits >> (32 - n);
    b->bits <<= n;
    b->count -= n;
    return value;
}

/*
 * Nemesis: a stream of runs, each "n dots of colour c".  A code of up to 8 bits stands for a frequent run; the bits 111111
 * announce a rare one in plain form (3 bits length - 1, 4 bits colour).  codes[next 8 bits] = length of the code
 * | dots of the run << 4 | colour << 8, or 0 for the plain form.  folded: every line was combined with the line before it.
 */
struct TileJob { struct Bits stream; u32 *out, *end; const u16 *codes; u32 folded; };

FAST("tiles") void unpack_tiles(const struct TileJob *job)
{
    const u16 *codes = job->codes, *from = job->stream.from;
    u32 bits = job->stream.bits, line = 0, before = 0, folded = job->folded;
    u32 *out = job->out, *end = job->end;
    int count = job->stream.count, room = 8;            /* room: dots still missing in this line */

    for (;;) {
        u32 code = codes[bits >> 24], colour;
        int dots;
        if (code) {
            colour = code >> 8;
            dots = code >> 4 & 15;
            bits <<= code & 15;
            count -= code & 15;
        } else {
            bits <<= 6;
            dots = (bits >> 29) + 1;
            colour = bits >> 25 & 15;
            bits <<= 7;
            count -= 13;
        }
        if (count <= 16) {                              /* always at least 13 bits in hand */
            bits |= (u32)*from-- << (16 - count);
            count += 16;
        }
        colour |= colour << 4;
        colour |= colour << 8;
        colour |= colour << 16;
        if (dots < room) {
            line = line >> (dots * 4) | colour << (32 - dots * 4);
            room -= dots;
            continue;
        }
        line = room == 8 ? colour : line >> (room * 4) | colour << (32 - room * 4);
        if (folded)
            before = line ^= before;
        *out++ = line;
        if (out == end)
            return;
        dots -= room;
        room = 8 - dots;
        line = colour;                                  /* what is too much is pushed out again */
    }
}

/*
 * Enigma: runs of cells that repeat, count up or count down.  width: bits of a tile number in plain form; mirror: which of
 * the two mirror bits stand in front of it.  Returns the number of cells.
 */
struct MapJob { struct Bits stream; u16 *out, *end; u32 base, next, common, width, mirror; };

static inline __attribute__((always_inline)) u32 unpack_any_map(const struct MapJob *job)
{
    struct Bits stream = job->stream;
    u32 next = job->next;
    u16 *out = job->out, *end = job->end;
    for (;;) {
        u32 kind = take(&stream, 2), cell = 0, step = 0;
        if (kind >= 2)
            kind = kind << 1 | take(&stream, 1);        /* 0, 1, 4, 5, 6, 7 */
        int more = take(&stream, 4);
        if (kind == 7 && more == 15)
            return out - job->out;
        for (int first = 1; more >= 0 && out < end; more--, first = 0) {
            if (kind == 0) {
                cell = next++;
            } else if (kind == 1) {
                cell = job->common;
            } else if (kind == 7 || first) {
                cell = job->base;
                if (job->mirror & 2)
                    cell |= take(&stream, 1) << 12;
                if (job->mirror & 1)
                    cell |= take(&stream, 1) << 11;
                cell += take(&stream, job->width);
                step = kind == 5 ? 1 : kind == 6 ? -1 : 0;
            } else {
                cell += step;
            }
            *out++ = cell;
        }
    }
}

FAST("map") u32 unpack_map(const struct MapJob *job) { return unpack_any_map(job); }

/* ---- calling them ---- */

/* Reads the list of codes in front of the tiles; returns the address of the first bit. */
static u32 read_codes(u32 a, u16 *codes)
{
    u32 colour = 0, next = byte_at(a++), i;
    for (i = 0; i < 256; i++)
        codes[i] = 0;
    while (next != 0xFF) {
        if (next & 0x80) {
            colour = next & 15;
            next = byte_at(a++);
        }
        u32 length = next & 15, dots = (next >> 4) + 1;
        u32 first = byte_at(a++) << (8 - length);
        for (i = 0; i < 1u << (8 - length); i++)
            codes[first + i] = length | dots << 4 | colour << 8;
        next = byte_at(a++);
    }
    return a;
}

void get_tiles(u32 a, u32 wanted, u32 *to, u16 *codes)
{
    u32 code[TILE_CODE_WORDS], folded = half_at(a) >> 15;
    struct TileJob job = {{0, 0, 0}, to, to + wanted * 8, codes, folded};

    a = read_codes(a + 2, codes);
    if (a & 1) {
        job.stream.bits = byte_at(a++) << 24;
        job.stream.count = 8;
    }
    job.stream.from = ORIGINAL_HALF(a);
    while (job.stream.count <= 16) {
        job.stream.bits |= (u32)*job.stream.from-- << (16 - job.stream.count);
        job.stream.count += 16;
    }
    copy_code(code, tile_code, TILE_CODE_WORDS);
    ((void (*)(const struct TileJob *))code)(&job);
}

static struct MapJob map_job(u32 a, u32 base, u16 *to, u32 most)
{
    return (struct MapJob){{ORIGINAL_HALF(a + 6), 0, 0}, to, to + most, base, half_at(a + 2) + base, half_at(a + 4) + base, byte_at(a), byte_at(a + 1)};
}

u32 get_map(u32 a, u32 base, u16 *to, u32 most)
{
    u32 code[MAP_CODE_WORDS];
    struct MapJob job = map_job(a, base, to, most);
    copy_code(code, map_code, MAP_CODE_WORDS);
    return ((u32 (*)(const struct MapJob *))code)(&job);
}

u32 get_map_slowly(u32 a, u32 base, u16 *to, u32 most)
{
    struct MapJob job = map_job(a, base, to, most);
    return unpack_any_map(&job);
}

u16 gba_colour(u32 c)
{
    const u8 *five_bits = (const u8 *)0x08872A90;       /* a table of the game */
    return five_bits[c >> 1 & 7] | five_bits[c >> 5 & 7] << 5 | five_bits[c >> 9 & 7] << 10;
}
