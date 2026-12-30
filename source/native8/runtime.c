/* runtime.c - runs the translated 8-bit games on the GBA, inside the 8-bit engine of the collection.
 *
 * The counterpart for other computers is source/portable/z80/z80_run.c.  The engine calls core.s for a time slice (about half
 * a picture), core.s calls z80_slice(). */
#include "z80.h"

/* core.s */
extern const u32 step_table[256];
s32 core_step(s32 left, u32 core_table);
s32 core_step_interrupt(s32 left, u32 core_table);
s32 core_run(s32 left);
u32 run_native(Z80Function *function, u32 number);
void z80_leave(u32 place) __attribute__((noreturn));

#define NOT_FOUND 0xFFFFFFFFu

typedef u16 __attribute__((may_alias)) u16_alias;
typedef u32 __attribute__((may_alias)) u32_alias;

#ifdef FIND_PLACES
#define KNOWN 32
#else
#define KNOWN 256                             /* a power of 2 */
#endif

/* The stack ends at 030079E4, there is code of the engine below.  A function of a game needs up to 400 bytes with everything it
 * calls directly (__init__.py measures that), a routine of the engine 150 and an interrupt 100.  The FM sound of Phantasy Star I
 * needs 550, but there the chain of calls is short (100 bytes).  Below these places no computed jump begins another chain. */
#define STACK_END         0x030079E4u
#define LOWEST_STACK      (STACK_END + 400 + 150 + 100)
#define LOWEST_STACK_WITH_FM (STACK_END + 100 + 550 + 100)

struct State {
    u32 stack;                                /* core.s: the stack pointer to which z80_leave returns */
    const struct Z80Program *program;         /* the game that runs */
    u32 lowest_stack;
    u32 core_table;                           /* the real one while ours is in the record */
    const volatile u8 *is_fast_port, *port_value;     /* one byte for each port: whether its value stands ready, and the value */
    struct {
        u32 place, entry;
    } known[KNOWN];                           /* places that were found lately */
};

extern struct State state;                    /* link script */

extern const struct Z80Program phantasy_star_1_program __attribute__((weak)), adventure_program __attribute__((weak)), gaiden_program __attribute__((weak));

/* The images of the games in the ROM and the programs that were made from them. */
const struct {
    u32 image;
    const struct Z80Program *program;
} native_games[] = {
    {0x082D3B80, &phantasy_star_1_program},
    {0x08353B80, &adventure_program},
    {0x09EF2D50, &gaiden_program},
    {0, 0},
};

#define BANK_REGISTERS ((const volatile u8 *)0x02018AF2)      /* what was written to FFFC-FFFF */

/* ---- places ---- */

u32 z80_far(u32 address)
{
    u32 slot = address >> 14;

    return slot == 1 || slot == 2 ? (u32)BANK_REGISTERS[slot + 1] << 16 | address : address;
}

static u32 search(u32 place)
{
    const struct Z80Program *program = state.program;
    u32 bank = place >> 16, address = place & 0xFFFF;

    if (bank >= program->banks)
        return NOT_FOUND;
    const u16 *entry_address = program->entry_address;
    u32 low = program->first_entry[bank], end = program->first_entry[bank + 1], high = end;
    while (low < high) {
        u32 middle = (low + high) / 2;
        if (entry_address[middle] < address)
            low = middle + 1;
        else
            high = middle;
    }
    return low < end && entry_address[low] == address ? low : NOT_FOUND;
}

/* The number of the entry at a place.  0 stands for "not used yet" in the list, so places are kept with the top bit set. */
static u32 find(u32 place)
{
    u32 key = place | 0x80000000u, line = (place ^ place >> 8) % KNOWN;

    if (state.known[line].place != key) {
        state.known[line].entry = search(place);
        state.known[line].place = key;
    }
    return state.known[line].entry;
}

/* A computed jump, or a call that may come back to its own function. */
u32 z80_go(u32 address)
{
    const struct Z80Program *program = state.program;
    u32 place = z80_far(address & 0xFFFF), entry = find(place), sp;

    asm("mov %0, sp" : "=r"(sp));
    if (entry == NOT_FOUND || sp < state.lowest_stack)
        z80_leave(place);
    return program->function[program->entry_function[entry]](program->entry_number[entry]);
}

/* ---- memory ---- */

u32 z80_pop(void)
{
    u32 sp = SP, value = z80_read16(sp);

    SP = sp + 2;
    return value;
}

u32 z80_read16(u32 address)
{
    u32 low = fast_read(address & 0xFFFF);

    return low | fast_read((address + 1) & 0xFFFF) << 8;
}

void z80_write16(u32 address, u32 value)
{
    fast_write(address & 0xFFFF, value & 0xFF);
    fast_write((address + 1) & 0xFFFF, value >> 8 & 0xFF);
}

u32 decimal_adjust(u32 a_and_flags)
{
    const u16 *table = (const u16 *)CONTEXT32(0x188);         /* the engine's: A, then C, N, H */
    u32 f = a_and_flags >> 8;

    return table[(a_and_flags & 0xFF) | (f & (CARRY | SUBTRACT)) << 8 | (f & HALF) << 6];
}

/* LDIR: 21 T states per byte, 16 for the last one; a byte begins as long as time is left. */
u32 z80_copy_block(void)
{
    u32 count = BC ? BC : 0x10000, value = 0, stopped = 0;

    if (left <= 0)
        return 1;
    u32 in_time = (u32)(left + 20) / 21;
    if (count > in_time) {
        count = in_time;
        stopped = 1;
    }
    u32 from = HL, to = DE;
    for (u32 i = 0; i < count; i++) {
        value = fast_read((from + i) & 0xFFFF);
        fast_write((to + i) & 0xFFFF, value);
    }
    HL = from + count;
    DE = to + count;
    BC -= count;
    left -= 21 * count - (stopped ? 0 : 5);
    value += A;
    F = (F & (SIGN | ZERO | CARRY)) | (value & FLAG_3) | (value & 2) << 4 | (stopped ? PARITY : 0);
    return stopped;
}

/* ---- the picture chip ---- */

static void copy(u8 *to, const u8 *from, u32 count)
{
    if ((((u32)to ^ (u32)from) & 1) == 0 && count > 3) {
        if ((u32)to & 1) {
            *to++ = *from++;
            count--;
        }
        if ((((u32)to ^ (u32)from) & 2) == 0) {
            if ((u32)to & 2) {
                *(u16_alias *)to = *(const u16_alias *)from;
                to += 2, from += 2, count -= 2;
            }
            for (; count >= 4; to += 4, from += 4, count -= 4)
                *(u32_alias *)to = *(const u32_alias *)from;
        }
        for (; count >= 2; to += 2, from += 2, count -= 2)
            *(u16_alias *)to = *(const u16_alias *)from;
    }
    while (count--)
        *to++ = *from++;
}

/* Sends bytes to the data port: what the engine's routine at 0300031C does for each of them, for many at once.  The engine has a copy
 * of the picture chip's memory and notes what has changed: a bit for every tile (32 bytes), one for every place of the screen (2 bytes),
 * and one for the table of the sprites.  Not for the memory of colours. */
enum { ADDRESS = 0x194, TO_COLOURS = 0x198, SECOND_BYTE = 0x199, LAST_BYTE = 0x19A, SPRITES_CHANGED = 0x19B, MEMORY = 0x19C,
       TILES_CHANGED = 0x1A0, SCREEN_CHANGED = 0x1A4, SCREEN = 0x1A8, SPRITES = 0x1AC, SCREEN_SIZE = 0x800, DATA_PORT = 0xBE, TILE = 32 };

/* 1 to 32 bytes, all inside one tile, have been written to this address */
INLINE void note_change(u32 to, u32 bytes)
{
    /* the tables begin at multiples of 100h, so a tile is inside or outside as a whole */
    ((volatile u8 *)CONTEXT32(TILES_CHANGED))[to >> 8] |= 1 << (to >> 5 & 7);
    u32 place = (to - CONTEXT32(SCREEN)) & 0x3FFF;
    if (place < SCREEN_SIZE)
        for (u32 cell = place >> 1; cell <= (place + bytes - 1) >> 1; cell++)
            ((volatile u8 *)CONTEXT32(SCREEN_CHANGED))[cell >> 3] |= 1 << (cell & 7);
    place = (to - CONTEXT32(SPRITES)) & 0x3FFF;
    if (place < 0x40 || (place >= 0x80 && place < 0x100))
        CONTEXT8(SPRITES_CHANGED) = 1;
    CONTEXT32(ADDRESS) = (to + bytes) & 0x3FFF;
}

static void output_piece(const u8 *source, u32 piece)
{
    u32 to = CONTEXT32(ADDRESS);

    copy((u8 *)CONTEXT32(MEMORY) + to, source, piece);
    note_change(to, piece);
    CONTEXT8(LAST_BYTE) = source[piece - 1];
}

static void output_run(u32 from, u32 count)
{
    if (CONTEXT8(TO_COLOURS) == 3) {
        for (; count; count--, from++)
            z80_port_out(DATA_PORT, fast_read(from & 0xFFFF));
        return;
    }
    CONTEXT8(SECOND_BYTE) = 0;
    while (count) {
        from &= 0xFFFF;                       /* one piece: a tile at most, and within a page of the Z80's memory */
        u32 piece = TILE - (CONTEXT32(ADDRESS) & (TILE - 1)), page = 0x400 - (from & 0x3FF);
        if (piece > page)
            piece = page;
        if (piece > count)
            piece = count;
        output_piece(*(const u8 *const *)(CONTEXT + (from >> 10 << 2)) + from, piece);
        from += piece;
        count -= piece;
    }
}

/*
 * Phantasy Star I, 01:6E33: unpacks the walls of a dungeon, a whole screen of tiles for every step.  Three of the four planes of a tile are
 * in the data, the fourth is all three together.  A record begins with a number: 1 to 7F = that many lines, all like the one that
 * follows; 80 + n = n different lines; 0 = the end.  Translated instruction by instruction this needed half the processor.
 *   6E33 the next record, 6E3B inside of equal lines, 6E58 inside of different ones; B = lines that are left.
 */
static u32 draw_wall_tiles(u32 here)
{
    enum { NEXT_RECORD = 0x16E33, EQUAL_LINES = 0x16E3B, DIFFERENT_LINES = 0x16E58, TIME_OF_EQUAL = 116, TIME_OF_DIFFERENT = 119 };
    u32 from = HL, lines = here == NEXT_RECORD ? 0 : B ? B : 0x100, a = A;

    CONTEXT8(SECOND_BYTE) = 0;
    while (left > 0) {
        if (!lines) {
            a = fast_read(from & 0xFFFF);
            if (!a) {
                HL = from;
                A = 0;
                B = 0;
                F = ZERO | PARITY;
                left -= 22;
                return POP_FAR();
            }
            here = a & 0x80 ? DIFFERENT_LINES : EQUAL_LINES;
            lines = a & 0x7F ? a & 0x7F : 0x100;
            from++;
            left -= 60;
        }
        u32 to = CONTEXT32(ADDRESS), room = (TILE - (to & (TILE - 1))) / 4, some = lines < room ? lines : room, bytes = some * 4;
        u32_alias *next = (u32_alias *)(CONTEXT32(MEMORY) + to), *end = next + some;
        u32 value;
        u8 passes_page = (from & 0x3FF) > 0x400 - 3 * TILE / 4, one[3 * TILE / 4];
        const u8 *source = *(const u8 *const *)(CONTEXT + ((from & 0xFFFF) >> 10 << 2)) + (from & 0xFFFF);

        if (passes_page) {
            for (u32 i = 0; i < sizeof one; i++)
                one[i] = fast_read((from + i) & 0xFFFF);
            source = one;
        }
        if (here == EQUAL_LINES) {
            a = source[0] | source[1] | source[2];
            value = source[0] | source[1] << 8 | source[2] << 16 | a << 24;
            do
                *next++ = value;
            while (next != end);
            left -= some * TIME_OF_EQUAL;
        } else {
            do {
                u32 first = source[0], second = source[1], third = source[2];
                a = first | second | third;
                *next++ = first | second << 8 | third << 16 | a << 24;
                source += 3;
            } while (next != end);
            from += some * 3;
            left -= some * TIME_OF_DIFFERENT;
        }
        note_change(to, bytes);
        CONTEXT8(LAST_BYTE) = a;
        lines -= some;
        if (!lines && here == EQUAL_LINES)
            from += 3;
    }
    HL = from;
    A = a;
    B = lines;
    return (lines ? here : NEXT_RECORD) | STOPPED;
}

/* LD A,(HL), OUT (0BEh),A and so on, as many turns as begin in time; the caller changes the pointer and the counter. */
u32 z80_output_loop(u32 from, u32 count, u32 t_states)
{
    u32 in_time = (u32)(left + (s32)t_states - 1) / t_states;           /* left is more than 0, there was a check */

    if (count > in_time)
        count = in_time;
    output_run(from, count);
    left -= count * t_states;
    A = fast_read((from + count - 1) & 0xFFFF);
    return count;
}

/* some OUTI behind each other; the caller counts the time */
void z80_output_run(u32 count)
{
    u32 from = HL, port = C;

    if ((port & 0xC1) == 0x80)
        output_run(from, count);
    else
        for (u32 i = 0; i < count; i++)
            z80_port_out(port, fast_read((from + i) & 0xFFFF));
    HL = from + count;
    B -= count;
    F = (F & ~ZERO) | (B ? 0 : ZERO) | SUBTRACT;
}

/* OTIR: 21 T states per byte, 16 for the last one; a byte begins as long as time is left. */
u32 z80_output_block(void)
{
    u32 from = HL, count = B ? B : 0x100, port = C, stopped = 0;

    if (left <= 0)
        return 1;
    u32 in_time = (u32)(left + 20) / 21;
    if (count > in_time) {
        count = in_time;
        stopped = 1;
    }
    if ((port & 0xC1) == 0x80)
        output_run(from, count);
    else
        for (u32 i = 0; i < count; i++)
            z80_port_out(port, fast_read((from + i) & 0xFFFF));
    HL = from + count;
    B -= count;
    left -= 21 * count - (stopped ? 0 : 5);
    if (!stopped)
        F = F | ZERO | SUBTRACT;
    return stopped;
}

/* ---- the core ---- */

#ifdef FIND_PLACES                            /* tools/native8/find_places.py: places that only computed jumps reach */
#define on_the_way (*(u32 *)0x0203DEFC)       /* the last place was translated: this one is where a computed jump leads to */
#define FOUND_A_NEW_PLACE(place) do { if (on_the_way) add_place(place); on_the_way = 0; } while (0)
#define ON_THE_WAY()             on_the_way = 1
static void add_place(u32 place)
{
    u32 *list = (u32 *)0x0203D700;

    while (*list && *list != (place | 0x80000000u) && (u32)list < 0x0203DEF8)
        list++;
    *list = place | 0x80000000u;
}
#else
#define FOUND_A_NEW_PLACE(place) ((void)0)
#define ON_THE_WAY()             ((void)0)
#endif

u32 z80_core_step(u32 here)
{
    REGS.pc = here;
    left = core_step(left, state.core_table);
    return z80_far(REGS.pc);
}

u32 z80_engine_loop(u32 here)
{
    if (state.program == &phantasy_star_1_program && here >> 16 == 1 && (here & 0xFFFF) >= 0x6E33 && (here & 0xFFFF) <= 0x6E58
        && CONTEXT8(TO_COLOURS) != 3 && !(CONTEXT32(ADDRESS) & 3))
        return draw_wall_tiles(here);
    u32 place = z80_core_step(here);

#ifdef FIND_EXITS                             /* a list of (loop, where it went on), for the files *.machine */
    u32 *list = (u32 *)0x0203D700;
    while (*list && (list[0] != here || list[1] != place))
        list += 2;
    list[0] = here;
    list[1] = place;
#endif
    return place;
}

/* The engine keeps the two lists of ports behind its record.  While Phantasy Star I runs, the FM sound has this place; then
 * the lists are somewhere else, and the engine changes its own instruction that finds them. */
static void find_port_lists(void)
{
    enum { ENGINE_LOADS_LIST = 0x030002C8 };
    const u32 from_the_record = 0xE59411E0;                   /* LDR R1,[R4,#0x1E0] */

    if (*(const volatile u32 *)ENGINE_LOADS_LIST == from_the_record) {
        state.is_fast_port = (const volatile u8 *)CONTEXT32(0x1E0);
        state.port_value = (const volatile u8 *)CONTEXT32(0x1E4);
    } else {
        state.is_fast_port = &CONTEXT8(CONTEXT_IS_FAST_PORT);
        state.port_value = &CONTEXT8(CONTEXT_PORT_VALUE);
    }
}

u32 z80_port_to_a(u32 here, u32 port, u32 t_states)
{
    if (!state.is_fast_port[port] || (port & 0xC1) == 0x40)       /* 40h: the counter of lines, always new */
        return z80_core_step(here);
    A = state.port_value[port];
    CONTEXT32(CONTEXT_FAST_READS)++;
    left -= t_states;
    return here + 2;
}

/* The interrupt of the picture (IM 1).  The core first carries out one more instruction; after EI that is necessary, everywhere
 * else it would only lead to a place in the middle of a translated piece, and the core would have to do the rest of it. */
static void take_interrupt(void)
{
    CONTEXT8(CONTEXT_INTERRUPT) = 0;
    IFF1 = IFF2 = 0;
    PUSH(REGS.pc);
    REGS.pc = 0x38;
    left -= 13;
}

/* Runs the program for so many T states.  Returns the rest, which is 0 or less.  Called by core.s. */
s32 z80_slice(s32 t_states, const struct Z80Program *program)
{
    u32 place = 0;

    if (state.program != program || REGS.pc == 0) {      /* a game begins: forget the places of the last one */
        state.program = program;
        state.lowest_stack = program == &phantasy_star_1_program ? LOWEST_STACK_WITH_FM : LOWEST_STACK;
        for (u32 i = 0; i < KNOWN; i++)
            state.known[i].place = 0;
#ifdef FIND_EXITS
        for (u32 i = 0; i < 256; i++)
            ((u32 *)0x0203D700)[i] = 0;
#endif
    }

    REGS.budget = t_states;                   /* the core counts the time inside a slice from here */
    left = t_states;
    find_port_lists();
    state.core_table = CONTEXT32(CONTEXT_CORE_TABLE);
    CONTEXT32(CONTEXT_CORE_TABLE) = (u32)step_table;

    while (left > 0 && !(place & STOPPED)) {
        if (CONTEXT8(CONTEXT_HALTED))
            left = core_run(left);            /* only the end of the HALT, because step_table is in the record */
        else if (CONTEXT8(CONTEXT_INTERRUPT) && IFF1) {
            if (place & AFTER_EI || CONTEXT8(CONTEXT_MODE) != 1)
                left = core_step_interrupt(left, state.core_table);
            else
                take_interrupt();
            place = 0;
        } else {
            u32 entry = find(z80_far(REGS.pc));
            if (entry == NOT_FOUND) {
                FOUND_A_NEW_PLACE(z80_far(REGS.pc));
                left = core_step(left, state.core_table);
                if (CONTEXT8(CONTEXT_CHECK))  /* it was EI, and an interrupt waits: the core wants one more instruction */
                    left = core_step(left, state.core_table);
            } else {
                place = run_native(program->function[program->entry_function[entry]], program->entry_number[entry]);
                REGS.pc = place;
                ON_THE_WAY();
            }
        }
    }
    CONTEXT32(CONTEXT_CORE_TABLE) = state.core_table;
    return left > 0 ? core_run(left) : left;                    /* more than 0: HALT */
}
