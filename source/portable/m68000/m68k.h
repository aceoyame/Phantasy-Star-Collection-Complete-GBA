/* m68k.h - the words in which a translated 68000 program is written (translate.py makes the programs).
 *
 *     registers        D0 to D7, A0 to A7; D0W and D0B are the lower 16 and 8 bits; SP = A7
 *     flags            FLAG_X, FLAG_N, FLAG_Z, FLAG_V, FLAG_C: 0 or 1, right only where the program reads them
 *     memory           RB(address), RW, RL read 8, 16, 32 bits; WB(address, value), WW, WL write; PUSH_L, POP_L use the stack
 *     time             TIME(cycles, instructions): so much passes in the next lines
 *                      CHECK(address): if no time is left, the program goes on here later
 *     hooks            HOOK(address): a place where the game was changed.  The machine around may look at everything, change it, or
 *                      hold the program here
 *     flow             CALL(function, number, return_address), CALL_FAR(address, return_address), GO(address)
 *
 * Every function returns the address where the program goes on.  A call puts the return address on the stack of the 68000, as the
 * original does, because some programs look at it or take it away. */
#ifndef M68K_H
#define M68K_H
#include <stdint.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
typedef int64_t s64;

#define NEVER  __builtin_unreachable()
#define INLINE static inline __attribute__((always_inline))

/* ---- the processor --------------------------------------------------------------------------------------------------- */

union M68kData {
    u32 all;
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    struct { u16 low, high; } half;
    struct { u8 low, b1, b2, b3; } quarter;
#else
    struct { u16 high, low; } half;
    struct { u8 b3, b2, b1, low; } quarter;
#endif
};

struct M68000 {
    union M68kData d[8];
    u32 a[8];
    u32 other_stack;                          /* the stack pointer of the mode that is not running: user or supervisor */
    u32 pc;                                   /* between two functions */
    u8 x, n, z, v, c;
    u8 supervisor, interrupt_mask;
    u8 waits;                                 /* STOP: until the next interrupt */
};

extern struct M68000 m68k;
extern s32 m68k_left;                         /* cycles that are left of the time slice */
extern u32 m68k_done;                         /* instructions so far, for the comparison with the original */

#define D0  m68k.d[0].all
#define D1  m68k.d[1].all
#define D2  m68k.d[2].all
#define D3  m68k.d[3].all
#define D4  m68k.d[4].all
#define D5  m68k.d[5].all
#define D6  m68k.d[6].all
#define D7  m68k.d[7].all
#define D0W m68k.d[0].half.low
#define D1W m68k.d[1].half.low
#define D2W m68k.d[2].half.low
#define D3W m68k.d[3].half.low
#define D4W m68k.d[4].half.low
#define D5W m68k.d[5].half.low
#define D6W m68k.d[6].half.low
#define D7W m68k.d[7].half.low
#define D0B m68k.d[0].quarter.low
#define D1B m68k.d[1].quarter.low
#define D2B m68k.d[2].quarter.low
#define D3B m68k.d[3].quarter.low
#define D4B m68k.d[4].quarter.low
#define D5B m68k.d[5].quarter.low
#define D6B m68k.d[6].quarter.low
#define D7B m68k.d[7].quarter.low
#define A0  m68k.a[0]
#define A1  m68k.a[1]
#define A2  m68k.a[2]
#define A3  m68k.a[3]
#define A4  m68k.a[4]
#define A5  m68k.a[5]
#define A6  m68k.a[6]
#define A7  m68k.a[7]
#define SP  m68k.a[7]
#define USER_STACK m68k.other_stack           /* the programs run in supervisor mode */

#define FLAG_X m68k.x
#define FLAG_N m68k.n
#define FLAG_Z m68k.z
#define FLAG_V m68k.v
#define FLAG_C m68k.c

/* ---- memory ------------------------------------------------------------------------------------------------------------
 *
 * RAM and ROM are kept as 16 bit words in the byte order of the computer that runs this. */

extern u16 m68k_ram[0x8000];                  /* FF0000-FFFFFF, and again below */
extern const u16 *m68k_rom;                   /* from 0 on */
extern u32 m68k_rom_size;

/* the machine around the processor */
struct M68kMachine {
    u32 (*read)(u32 address, int size);       /* everything that is neither ROM nor RAM; size 1, 2 or 4 */
    void (*write)(u32 address, int size, u32 value);
    int (*interrupt_level)(void);             /* 0 = nobody wants one */
    void (*interrupt_begins)(int level);
    int (*hook)(u32 address);                 /* 1: the program goes on at m68k.pc, which was set; may be 0 */
};
extern const struct M68kMachine *m68k_machine;

#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
#define M68K_BYTE(words, at) (((u8 *)(words))[(at) ^ 1])
#else
#define M68K_BYTE(words, at) (((u8 *)(words))[at])
#endif

INLINE int is_ram(u32 address)
{
    return (address & 0xE00000) == 0xE00000;
}

INLINE u32 RB(u32 address)
{
    address &= 0xFFFFFF;
    if (is_ram(address))
        return M68K_BYTE(m68k_ram, address & 0xFFFF);
    return address < m68k_rom_size ? M68K_BYTE(m68k_rom, address) : m68k_machine->read(address, 1);
}

INLINE u32 RW(u32 address)
{
    address &= 0xFFFFFF;
    if (is_ram(address))
        return m68k_ram[(address & 0xFFFF) >> 1];
    return address < m68k_rom_size ? m68k_rom[address >> 1] : m68k_machine->read(address, 2);
}

INLINE u32 RL(u32 address)
{
    address &= 0xFFFFFF;
    if (is_ram(address))
        return (u32)m68k_ram[(address & 0xFFFF) >> 1] << 16 | m68k_ram[((address + 2) & 0xFFFF) >> 1];
    return address < m68k_rom_size ? (u32)m68k_rom[address >> 1] << 16 | m68k_rom[(address >> 1) + 1] : m68k_machine->read(address, 4);
}

INLINE void WB(u32 address, u32 value)
{
    address &= 0xFFFFFF;
    if (is_ram(address))
        M68K_BYTE(m68k_ram, address & 0xFFFF) = value;
    else
        m68k_machine->write(address, 1, value & 0xFF);
}

INLINE void WW(u32 address, u32 value)
{
    address &= 0xFFFFFF;
    if (is_ram(address))
        m68k_ram[(address & 0xFFFF) >> 1] = value;
    else
        m68k_machine->write(address, 2, value & 0xFFFF);
}

INLINE void WL(u32 address, u32 value)
{
    address &= 0xFFFFFF;
    if (is_ram(address)) {
        m68k_ram[(address & 0xFFFF) >> 1] = value >> 16;
        m68k_ram[((address + 2) & 0xFFFF) >> 1] = value;
    } else
        m68k_machine->write(address, 4, value);
}

INLINE void PUSH_L(u32 value)
{
    SP -= 4;
    WL(SP, value);
}

INLINE void PUSH_W(u32 value)
{
    SP -= 2;
    WW(SP, value);
}

INLINE u32 POP_L(void)
{
    u32 value = RL(SP);

    SP += 4;
    return value;
}

INLINE u32 POP_W(void)
{
    u32 value = RW(SP);

    SP += 2;
    return value;
}

/* MOVEP: every second byte */
#define MOVEP_TO_MEMORY_W(address, value)                                                                              \
    do {                                                                                                               \
        u32 at_ = (address), v_ = (value);                                                                             \
        WB(at_, v_ >> 8);                                                                                              \
        WB(at_ + 2, v_);                                                                                               \
    } while (0)
#define MOVEP_TO_MEMORY_L(address, value)                                                                              \
    do {                                                                                                               \
        u32 to_ = (address), all_ = (value);                                                                           \
        MOVEP_TO_MEMORY_W(to_, all_ >> 16);                                                                            \
        MOVEP_TO_MEMORY_W(to_ + 4, all_);                                                                              \
    } while (0)
#define MOVEP_FROM_MEMORY_W(address) ({ u32 at_ = (address), v_ = RB(at_) << 8; v_ | RB(at_ + 2); })
#define MOVEP_FROM_MEMORY_L(address) ({ u32 to_ = (address), all_ = MOVEP_FROM_MEMORY_W(to_) << 16; all_ | MOVEP_FROM_MEMORY_W(to_ + 4); })

/* ---- time and flow ------------------------------------------------------------------------------------------------------ */

typedef u32 M68kFunction(u32 number);

struct M68kProgram {
    M68kFunction *const *function;
    u32 entries;
    const u32 *entry_address;                 /* sorted */
    const u16 *entry_function, *entry_number;
};

/* stack pointer and start address come from the ROM */
void m68k_reset(const struct M68kProgram *program, const struct M68kMachine *machine);
void m68k_run(int cycles);                    /* so much more time */
u32 m68k_go(u32 address);                     /* runs the function that has an entry there, if there is one */

/* for the tests */
extern unsigned long m68k_interpreted;        /* instructions that the interpreter had to run */
void m68k_interpret(void);

#define TIME(cycles, instructions) (m68k_left -= (cycles), m68k_done += (instructions))
#define CHECK(address)                                                                                                 \
    if (m68k_left <= 0)                                                                                                \
    return address
#define HOOK(address)                                                                                                  \
    if (m68k_machine->hook && m68k_machine->hook(address))                                                             \
    return m68k.pc

/* The function comes back to the return address, or the program is somewhere else and our caller has to look. */
#define CALL(function, number, return_address)                                                                         \
    do {                                                                                                               \
        PUSH_L(return_address);                                                                                        \
        u32 place = function(number);                                                                                  \
        if (place != (return_address))                                                                                 \
            return place;                                                                                              \
    } while (0)
#define CALL_FAR(address, return_address)                                                                              \
    do {                                                                                                               \
        u32 to_ = (address);                                                                                           \
        PUSH_L(return_address);                                                                                        \
        u32 place = m68k_go(to_);                                                                                      \
        if (place != (return_address))                                                                                 \
            return place;                                                                                              \
    } while (0)
#define GO(address) (address)

/* ---- the status register: supervisor, interrupt mask, flags -------------------------------------------------------------- */

u32 m68k_status(void);
void m68k_set_status(u32 value);
u32 m68k_exception(int vector, u32 return_address);       /* gives the address of its program */
u32 m68k_return_from_exception(void);
int m68k_interrupt_waits(void);               /* one that is not masked */
u32 m68k_unknown_instruction(u32 address);

#define GET_STATUS()              m68k_status()
#define SET_STATUS(value)         m68k_set_status(value)
#define EXCEPTION(vector, back)   m68k_exception(vector, back)
#define RETURN_FROM_EXCEPTION()   m68k_return_from_exception()
#define INTERRUPT_WAITS()         m68k_interrupt_waits()
#define WAIT_FOR_INTERRUPT()      (m68k.waits = 1)
#define UNKNOWN_INSTRUCTION(at)   m68k_unknown_instruction(at)

INLINE void SET_FLAGS(u32 value)
{
    FLAG_X = value >> 4 & 1;
    FLAG_N = value >> 3 & 1;
    FLAG_Z = value >> 2 & 1;
    FLAG_V = value >> 1 & 1;
    FLAG_C = value & 1;
}

/* ---- arithmetic ------------------------------------------------------------------------------------------------------------ */

#define EXCHANGE(one, other) do { u32 v_ = one; one = other; other = v_; } while (0)

/* a, b and the result r of an addition or subtraction: does the sign come out wrong? */
#define OVERFLOW_ADDB(a, b, r) ((((a) ^ (r)) & ((b) ^ (r))) >> 7 & 1)
#define OVERFLOW_ADDW(a, b, r) ((((a) ^ (r)) & ((b) ^ (r))) >> 15 & 1)
#define OVERFLOW_ADDL(a, b, r) ((((a) ^ (r)) & ((b) ^ (r))) >> 31 & 1)
#define OVERFLOW_SUBB(a, b, r) ((((a) ^ (b)) & ((a) ^ (r))) >> 7 & 1)
#define OVERFLOW_SUBW(a, b, r) ((((a) ^ (b)) & ((a) ^ (r))) >> 15 & 1)
#define OVERFLOW_SUBL(a, b, r) ((((a) ^ (b)) & ((a) ^ (r))) >> 31 & 1)

/* Everything below also stores the flags.  "wanted" says which ones somebody will read: X 16, N 8, Z 4, V 2, C 1. */
enum { WANT_X = 16, WANT_N = 8, WANT_Z = 4, WANT_V = 2, WANT_C = 1 };

u32 m68k_divide_unsigned(u32 number, u32 by, u32 wanted);
u32 m68k_divide_signed(u32 number, u32 by, u32 wanted);
u32 m68k_add_decimal(u32 a, u32 b);
u32 m68k_subtract_decimal(u32 a, u32 b);
u32 m68k_negate_decimal(u32 value);

#define DIVIDE_UNSIGNED(number, by, wanted) m68k_divide_unsigned(number, by, wanted)
#define DIVIDE_SIGNED(number, by, wanted)   m68k_divide_signed(number, by, wanted)
#define ADD_DECIMAL(a, b)                   m68k_add_decimal(a, b)
#define SUBTRACT_DECIMAL(a, b)              m68k_subtract_decimal(a, b)
#define NEGATE_DECIMAL(value)               m68k_negate_decimal(value)

/* a + b + X and a - b - X; Z stays 0 if it was: so several parts of a long number are tested together */
INLINE u32 add_with_x(u32 a, u32 b, int bits)
{
    u32 mask = bits == 32 ? 0xFFFFFFFFu : (1u << bits) - 1;
    u64 sum = (u64)a + b + FLAG_X;
    u32 r = (u32)sum & mask;

    FLAG_X = FLAG_C = sum >> bits & 1;
    FLAG_V = ((a ^ r) & (b ^ r)) >> (bits - 1) & 1;
    FLAG_N = r >> (bits - 1);
    FLAG_Z &= r == 0;
    return r;
}

INLINE u32 subtract_with_x(u32 a, u32 b, int bits)
{
    u32 mask = bits == 32 ? 0xFFFFFFFFu : (1u << bits) - 1;
    u64 difference = (u64)a - b - FLAG_X;
    u32 r = (u32)difference & mask;

    FLAG_X = FLAG_C = difference >> bits & 1;
    FLAG_V = ((a ^ b) & (a ^ r)) >> (bits - 1) & 1;
    FLAG_N = r >> (bits - 1);
    FLAG_Z &= r == 0;
    return r;
}

#define ADDX_B(a, b) add_with_x(a, b, 8)
#define ADDX_W(a, b) add_with_x(a, b, 16)
#define ADDX_L(a, b) add_with_x(a, b, 32)
#define SUBX_B(a, b) subtract_with_x(a, b, 8)
#define SUBX_W(a, b) subtract_with_x(a, b, 16)
#define SUBX_L(a, b) subtract_with_x(a, b, 32)

/* ---- shifts by a number that is only known now, 0 to 63 --------------------------------------------------------------------- */

INLINE void flags_of_shift(u32 r, u32 fell_out, u32 count, int bits, u32 wanted)
{
    if (wanted & WANT_N)
        FLAG_N = r >> (bits - 1) & 1;
    if (wanted & WANT_Z)
        FLAG_Z = r == 0;
    if (wanted & WANT_V)
        FLAG_V = 0;
    if (wanted & WANT_C)
        FLAG_C = count ? fell_out & 1 : 0;
    if ((wanted & WANT_X) && count)
        FLAG_X = fell_out & 1;
}

INLINE u32 shift_left(u32 value, u32 count, int bits, u32 wanted)
{
    u64 wide = count < 33 ? (u64)value << count : 0;
    u32 r = (u32)wide & (bits == 32 ? 0xFFFFFFFFu : (1u << bits) - 1);

    flags_of_shift(r, count <= (u32)bits ? (u32)(wide >> bits) : 0, count, bits, wanted);
    return r;
}

INLINE u32 shift_right(u32 value, u32 count, int bits, u32 wanted)
{
    u32 r = count < 32 ? value >> count : 0;

    flags_of_shift(r, count && count <= (u32)bits ? value >> (count - 1) : 0, count, bits, wanted);
    return r;
}

/* The sign stays. */
INLINE u32 shift_right_signed(u32 value, u32 count, int bits, u32 wanted)
{
    s32 wide = (s32)(value << (32 - bits)) >> (32 - bits);
    u32 r = (u32)(wide >> (count < 31 ? count : 31)) & (bits == 32 ? 0xFFFFFFFFu : (1u << bits) - 1);

    flags_of_shift(r, count ? (u32)(wide >> (count - 1 < 31 ? count - 1 : 31)) : 0, count, bits, wanted);
    return r;
}

/* Does the sign change at any time while the number moves to the left? */
INLINE u32 overflow_of_asl(u32 value, u32 count, int bits)
{
    u32 top = value << (32 - bits), moved = count >= 31 ? 0xFFFFFFFFu : ~(0xFFFFFFFFu >> (count + 1));

    if (count >= (u32)bits)
        return top != 0;
    return (top & moved) != 0 && (top & moved) != moved;
}

INLINE u32 shift_left_signed(u32 value, u32 count, int bits, u32 wanted)
{
    u32 r = shift_left(value, count, bits, wanted & ~WANT_V);

    if (wanted & WANT_V)
        FLAG_V = overflow_of_asl(value, count, bits);
    return r;
}

INLINE u32 rotate(u32 value, u32 count, int bits, int left, u32 wanted)
{
    u32 by = (left ? count : 0u - count) & (bits - 1), mask = bits == 32 ? 0xFFFFFFFFu : (1u << bits) - 1;
    u32 r = by ? (value << by | value >> (bits - by)) & mask : value;

    flags_of_shift(r, left ? r : r >> (bits - 1), count, bits, wanted & ~WANT_X);
    return r;
}

/* The X flag is one more bit of the number. */
INLINE u32 rotate_through_x(u32 value, u32 count, int bits, int left, u32 wanted)
{
    count %= bits + 1;
    while (count--) {
        u32 out = left ? value >> (bits - 1) & 1 : value & 1;
        value = left ? value << 1 | FLAG_X : value >> 1 | (u32)FLAG_X << (bits - 1);
        value &= bits == 32 ? 0xFFFFFFFFu : (1u << bits) - 1;
        FLAG_X = out;
    }
    flags_of_shift(value, FLAG_X, 1, bits, wanted & ~WANT_X);
    return value;
}

#define ASL_B(v, n, w)  shift_left_signed(v, n, 8, w)
#define ASL_W(v, n, w)  shift_left_signed(v, n, 16, w)
#define ASL_L(v, n, w)  shift_left_signed(v, n, 32, w)
#define ASR_B(v, n, w)  shift_right_signed(v, n, 8, w)
#define ASR_W(v, n, w)  shift_right_signed(v, n, 16, w)
#define ASR_L(v, n, w)  shift_right_signed(v, n, 32, w)
#define LSL_B(v, n, w)  shift_left(v, n, 8, w)
#define LSL_W(v, n, w)  shift_left(v, n, 16, w)
#define LSL_L(v, n, w)  shift_left(v, n, 32, w)
#define LSR_B(v, n, w)  shift_right(v, n, 8, w)
#define LSR_W(v, n, w)  shift_right(v, n, 16, w)
#define LSR_L(v, n, w)  shift_right(v, n, 32, w)
#define ROL_B(v, n, w)  rotate(v, n, 8, 1, w)
#define ROL_W(v, n, w)  rotate(v, n, 16, 1, w)
#define ROL_L(v, n, w)  rotate(v, n, 32, 1, w)
#define ROR_B(v, n, w)  rotate(v, n, 8, 0, w)
#define ROR_W(v, n, w)  rotate(v, n, 16, 0, w)
#define ROR_L(v, n, w)  rotate(v, n, 32, 0, w)
#define ROXL_B(v, n, w) rotate_through_x(v, n, 8, 1, w)
#define ROXL_W(v, n, w) rotate_through_x(v, n, 16, 1, w)
#define ROXL_L(v, n, w) rotate_through_x(v, n, 32, 1, w)
#define ROXR_B(v, n, w) rotate_through_x(v, n, 8, 0, w)
#define ROXR_W(v, n, w) rotate_through_x(v, n, 16, 0, w)
#define ROXR_L(v, n, w) rotate_through_x(v, n, 32, 0, w)

/* V of an ASL by a constant number */
#define OVERFLOW_ASLB(a, count) overflow_of_asl(a, count, 8)
#define OVERFLOW_ASLW(a, count) overflow_of_asl(a, count, 16)
#define OVERFLOW_ASLL(a, count) overflow_of_asl(a, count, 32)
#endif
