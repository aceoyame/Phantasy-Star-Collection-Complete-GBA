/* z80.h - the words in which a translated Z80 program is written (translate.py makes the programs).
 *
 *     registers, flags         A, BC, ...; between blocks the flags are in F, inside a block in the local variable f
 *     left                     T states that are left of the time slice
 *     memory                   RD(address), WR(address, value), RD16, WR16, PUSH, POP
 *     places                   FAR(address), GO(address), POP_FAR()
 *     ports                    PORT_AT, PORT_REPEAT_AT: the instruction at this place, with everything it brings
 *     interrupts               IFF1, IFF2, IM(mode), ENABLE_INTERRUPTS(place), RESTORE_INTERRUPTS()
 *
 * A place in the program is one number, bank << 16 | address; the bank counts only for addresses from 4000h to BFFFh.  Every
 * function returns the place where the program goes on.  When the time that is left is too short for what follows, it returns
 * this place with STOPPED added; then an interpreter has to go on instruction by instruction. */
#ifndef Z80_H
#define Z80_H
#ifndef GBA
#include "z80_machine.h"
#else                                         /* the GBA ROM: source/native8 */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed char s8;
typedef int s32;
#endif

#define NEVER  __builtin_unreachable()
#define INLINE static inline __attribute__((always_inline))

/* the flag register */
enum { CARRY = 1, SUBTRACT = 2, PARITY = 4, FLAG_3 = 8, HALF = 16, FLAG_5 = 32, ZERO = 64, SIGN = 128 };

/* the tables behind every translated program, see tables() in translate.py */
typedef u32 Z80Function(u32 number);
struct Z80Program {
    Z80Function *const *function;
    u32 banks;
    const u16 *first_entry;                   /* of each bank */
    const u16 *entry_address, *entry_function, *entry_number;
};

#ifdef GBA
#include "machine_gba.h"
#else
/* ---- the machine ------------------------------------------------------------------------------------------------------- */

#define REGS      z80
#define MORE_REGS z80
#define left      z80_left

INLINE u32 RD(u32 address)
{
    address &= 0xFFFF;
    const u8 *page = z80_page[address >> 13];
    return page ? page[address & 0x1FFF] : z80_machine->read(address);
}

INLINE void WR(u32 address, u32 value)
{
    address &= 0xFFFF;
    u8 *page = z80_page_to_write[address >> 13];
    if (page)
        page[address & 0x1FFF] = value;
    else
        z80_machine->write(address, value);
}

INLINE u32 RD16(u32 address)
{
    return RD(address) | RD(address + 1) << 8;
}

INLINE void WR16(u32 address, u32 value)
{
    WR(address, value);
    WR(address + 1, value >> 8);
}

INLINE void PUSH(u32 value)
{
    z80.sp -= 2;
    WR16(z80.sp, value);
}

INLINE u32 POP(void)
{
    u32 value = RD16(z80.sp);

    z80.sp += 2;
    return value;
}

u32 z80_far(u32 address);
u32 z80_go(u32 address);
u32 decimal_adjust(u32 a_and_flags);

#define FAR(address)  z80_far(address)
#define GO(address)   z80_go(address)
#define WAITING()     ((void)0)                 /* a loop that only an interrupt ends; the GBA lets the time pass at once */
#define POP_FAR()     z80_far(POP())
#define HALTED_AT(place) ((place) | STOPPED)

#define IFF1                  z80.iff1
#define IFF2                  z80.iff2
#define IM(mode)              z80.interrupt_mode = (mode)
#define REGISTER_I            z80.interrupt_page
#define REFRESH(steps)        z80.refresh = (z80.refresh & 0x80) | ((z80.refresh + (steps)) & 0x7F)
#define SET_REFRESH(value)    z80.refresh = (value)
#define GET_REFRESH()         z80.refresh
#define RESTORE_INTERRUPTS()  IFF1 = IFF2
#define ENABLE_INTERRUPTS(place)                                                                                       \
    IFF1 = IFF2 = 1;                                                                                                   \
    if (z80_machine->interrupt_wanted())                                                                               \
    return place

/* An instruction with a port may bring an interrupt. */
#define IN(port)         z80_machine->in(port)
#define OUT(port, value) z80_machine->out(port, value)
#define PORT_AT(here, after, t_states, operation)                                                                      \
    TIME(t_states);                                                                                                    \
    operation;                                                                                                         \
    if (IFF1 && z80_machine->interrupt_wanted()) {                                                                     \
        F = f;                                                                                                         \
        return after;                                                                                                  \
    }
#define PORT_REPEAT_AT(here, after, operation, again)                                                                  \
    REPEAT_AT(here, operation; if ((again) && IFF1 && z80_machine->interrupt_wanted()) { F = f; left -= 5; return here; }, again)
#define PORT_TO_A_AT(here, after, t_states, port) PORT_AT(here, after, t_states, A = IN(port))
#define OUT_AT(here, after, t_states, port, value) PORT_AT(here, after, t_states, OUT(port, value))
#define OUTI_AT(here, after, t_states, wanted)     PORT_AT(here, after, t_states, OUTI(wanted))
#define OTIR_AT(here, after, operation, again)     PORT_REPEAT_AT(here, after, operation, again)
#endif

/* ---- registers ----------------------------------------------------------------------------------------------------- */

#define A   REGS.a
#define F   REGS.f                            /* between blocks; inside a block the flags are the local variable f */
#define B   REGS.bc.half.high
#define C   REGS.bc.half.low
#define D   REGS.de.half.high
#define E   REGS.de.half.low
#define H   REGS.hl.half.high
#define L   REGS.hl.half.low
#define BC  REGS.bc.both
#define DE  REGS.de.both
#define HL  REGS.hl.both
#define SP  REGS.sp
#define IX  MORE_REGS.ix.both
#define IY  MORE_REGS.iy.both
#define IXH MORE_REGS.ix.half.high
#define IXL MORE_REGS.ix.half.low
#define IYH MORE_REGS.iy.half.high
#define IYL MORE_REGS.iy.half.low

/* ---- time and flow --------------------------------------------------------------------------------------------------- */

#define STOPPED                  0x01000000u
#define STOPPED_AT(address, bank) (STOPPED | (u32)(bank) << 16 | (address))

/* The next instructions, up to the next check, all begin within so many T states. */
#ifndef CHECK
#define CHECK(check, t_states)                                                                                         \
    if (left <= (t_states)) {                                                                                          \
        number = check;                                                                                                \
        goto stop;                                                                                                     \
    }
#endif
#define TIME(t_states) left -= (t_states)

/* The function comes back to the return address, or the program is somewhere else and our caller has to look. */
#define CALL(function, number, return_address, expected)                                                               \
    {                                                                                                                  \
        PUSH(return_address);                                                                                          \
        u32 place = function(number);                                                                                  \
        if (place != (expected))                                                                                       \
            return place;                                                                                              \
    }
#define CALL_FAR(address, return_address, expected)                                                                    \
    {                                                                                                                  \
        PUSH(return_address);                                                                                          \
        u32 place = GO(address);                                                                                       \
        if (place != (expected))                                                                                       \
            return place;                                                                                              \
    }

/* CPIR and its relatives: 21 T states per round, 16 for the last one */
#define REPEAT_AT(here, operation, again)                                                                              \
    for (;;) {                                                                                                         \
        if (left <= 0) {                                                                                               \
            F = f;                                                                                                     \
            return (here) | STOPPED;                                                                                   \
        }                                                                                                              \
        REFRESH(2);                                                                                                    \
        left -= 16;                                                                                                    \
        operation;                                                                                                     \
        if (!(again))                                                                                                  \
            break;                                                                                                     \
        left -= 5;                                                                                                     \
    }

/* ---- arithmetic ------------------------------------------------------------------------------------------------------
 *
 * "wanted" are the flags that somebody will read.  It is always a constant, so the compiler drops everything else. */

INLINE u32 sign_zero_35(u32 result, u32 wanted)
{
    u32 flags = result & (SIGN | FLAG_3 | FLAG_5) & wanted;

    if ((wanted & ZERO) && !(result & 255))
        flags |= ZERO;
    return flags;
}

/* the same with the parity, from a table */
INLINE u32 sign_zero_parity(u32 result, u32 wanted)
{
    return wanted & PARITY ? parity_table[result] & wanted : sign_zero_35(result, wanted);
}

INLINE u32 add8(u32 a, u32 value, u32 carry, u32 *f, const u32 wanted)
{
    u32 result = a + value + carry;

    if (wanted) {
        u32 flags = sign_zero_35(result, wanted);
        if (wanted & HALF)
            flags |= (a ^ value ^ result) & HALF;
        if (wanted & PARITY)
            flags |= ((a ^ result) & (value ^ result) & 0x80) >> 5;
        if (wanted & CARRY)
            flags |= result >> 8;
        *f = flags;
    }
    return result;
}

/* source_35: CP takes flags 3 and 5 from its operand, the others from the result */
INLINE void flags_of_subtraction(u32 a, u32 value, u32 result, u32 source_35, u32 *f, const u32 wanted)
{
    if (wanted) {
        u32 flags = (wanted & SUBTRACT) | (result & SIGN & wanted) | (source_35 & (FLAG_3 | FLAG_5) & wanted);
        if ((wanted & ZERO) && !(result & 255))
            flags |= ZERO;
        if (wanted & HALF)
            flags |= (a ^ value ^ result) & HALF;
        if (wanted & PARITY)
            flags |= ((a ^ value) & (a ^ result) & 0x80) >> 5;
        if (wanted & CARRY)
            flags |= result >> 8 & CARRY;
        *f = flags;
    }
}

INLINE u32 subtract8(u32 a, u32 value, u32 carry, u32 *f, const u32 wanted)
{
    u32 result = a - value - carry;

    flags_of_subtraction(a, value, result, result, f, wanted);
    return result;
}

INLINE u32 logic8(u32 result, u32 half, u32 *f, const u32 wanted)
{
    if (wanted)
        *f = sign_zero_parity(result, wanted) | (wanted & half);
    return result;
}

INLINE u32 increment8(u32 value, u32 *f, const u32 wanted)
{
    u32 result = (value + 1) & 255;

    if (wanted) {
        u32 flags = (*f & CARRY) | sign_zero_35(result, wanted);
        if ((wanted & HALF) && !(result & 15))
            flags |= HALF;
        if ((wanted & PARITY) && result == 0x80)
            flags |= PARITY;
        *f = flags;
    }
    return result;
}

INLINE u32 decrement8(u32 value, u32 *f, const u32 wanted)
{
    u32 result = (value - 1) & 255;

    if (wanted) {
        u32 flags = (*f & CARRY) | (wanted & SUBTRACT) | sign_zero_35(result, wanted);
        if ((wanted & HALF) && (result & 15) == 15)
            flags |= HALF;
        if ((wanted & PARITY) && result == 0x7F)
            flags |= PARITY;
        *f = flags;
    }
    return result;
}

INLINE u32 add16(u32 a, u32 value, u32 *f, const u32 wanted)
{
    u32 result = a + value;

    if (wanted) {
        u32 flags = (*f & (SIGN | ZERO | PARITY)) | (result >> 8 & (FLAG_3 | FLAG_5) & wanted);
        if (wanted & HALF)
            flags |= (a ^ value ^ result) >> 8 & HALF;
        if (wanted & CARRY)
            flags |= result >> 16;
        *f = flags;
    }
    return result;
}

INLINE u32 add16_with_carry(u32 a, u32 value, u32 *f, const u32 wanted)
{
    u32 result = a + value + (*f & CARRY);

    if (wanted) {
        u32 flags = (result >> 8 & (SIGN | FLAG_3 | FLAG_5)) | (result >> 16 & CARRY);
        if ((wanted & ZERO) && !(result & 0xFFFF))
            flags |= ZERO;
        if (wanted & HALF)
            flags |= (a ^ value ^ result) >> 8 & HALF;
        if (wanted & PARITY)
            flags |= ((a ^ result) & (value ^ result) & 0x8000) >> 13;
        *f = flags;
    }
    return result;
}

INLINE u32 subtract16_with_carry(u32 a, u32 value, u32 *f, const u32 wanted)
{
    u32 result = a - value - (*f & CARRY);

    if (wanted) {
        u32 flags = (result >> 8 & (SIGN | FLAG_3 | FLAG_5)) | SUBTRACT | (result >> 16 & CARRY);
        if ((wanted & ZERO) && !(result & 0xFFFF))
            flags |= ZERO;
        if (wanted & HALF)
            flags |= (a ^ value ^ result) >> 8 & HALF;
        if (wanted & PARITY)
            flags |= ((a ^ value) & (a ^ result) & 0x8000) >> 13;
        *f = flags;
    }
    return result;
}

/* the end of every shift: the result and the bit that fell out */
INLINE u32 shifted(u32 result, u32 fell_out, u32 *f, const u32 wanted)
{
    result &= 255;
    if (wanted)
        *f = sign_zero_parity(result, wanted) | (wanted & CARRY ? fell_out & 1 : 0);
    return result;
}

/* RLCA, RRCA, RLA, RRA: only the carry and flags 3 and 5 change */
INLINE u32 shifted_a(u32 result, u32 fell_out, u32 *f, const u32 wanted)
{
    result &= 255;
    if (wanted)
        *f = (*f & (SIGN | ZERO | PARITY)) | (result & (FLAG_3 | FLAG_5) & wanted) | (wanted & CARRY ? fell_out & 1 : 0);
    return result;
}

#define ADD8(value, wanted) A = add8(A, value, 0, &f, wanted)
#define ADC8(value, wanted) A = add8(A, value, f & CARRY, &f, wanted)
#define SUB8(value, wanted) A = subtract8(A, value, 0, &f, wanted)
#define SBC8(value, wanted) A = subtract8(A, value, f & CARRY, &f, wanted)
#define AND8(value, wanted) A = logic8(A & (value), HALF, &f, wanted)
#define XOR8(value, wanted) A = logic8((A ^ (value)) & 255, 0, &f, wanted)
#define OR8(value, wanted)  A = logic8((A | (value)) & 255, 0, &f, wanted)
#define NEG8(wanted)        A = subtract8(0, A, 0, &f, wanted)
#define CP8(value, wanted)                                                                                             \
    do {                                                                                                               \
        u32 v_ = (value), a_ = A;                                                                                      \
        flags_of_subtraction(a_, v_, a_ - v_, v_, &f, wanted);                                                         \
    } while (0)
#define INC8(value, wanted) increment8(value, &f, wanted)
#define DEC8(value, wanted) decrement8(value, &f, wanted)

#define ADD16(to, value, wanted) to = add16(to, value, &f, wanted)
#define ADC16(value, wanted)     HL = add16_with_carry(HL, value, &f, wanted)
#define SBC16(value, wanted)     HL = subtract16_with_carry(HL, value, &f, wanted)

#define RLC(value, wanted) ({ u32 v_ = (value); shifted(v_ << 1 | v_ >> 7, v_ >> 7, &f, wanted); })
#define RRC(value, wanted) ({ u32 v_ = (value); shifted(v_ >> 1 | v_ << 7, v_, &f, wanted); })
#define RL(value, wanted)  ({ u32 v_ = (value); shifted(v_ << 1 | (f & CARRY), v_ >> 7, &f, wanted); })
#define RR(value, wanted)  ({ u32 v_ = (value); shifted(v_ >> 1 | (f & CARRY) << 7, v_, &f, wanted); })
#define SLA(value, wanted) ({ u32 v_ = (value); shifted(v_ << 1, v_ >> 7, &f, wanted); })
#define SRA(value, wanted) ({ u32 v_ = (value); shifted(v_ >> 1 | (v_ & 0x80), v_, &f, wanted); })
#define SLL(value, wanted) ({ u32 v_ = (value); shifted(v_ << 1 | 1, v_ >> 7, &f, wanted); })
#define SRL(value, wanted) ({ u32 v_ = (value); shifted(v_ >> 1, v_, &f, wanted); })

#define RLCA(wanted) do { u32 a_ = A; A = shifted_a(a_ << 1 | a_ >> 7, a_ >> 7, &f, wanted); } while (0)
#define RRCA(wanted) do { u32 a_ = A; A = shifted_a(a_ >> 1 | a_ << 7, a_, &f, wanted); } while (0)
#define RLA(wanted)  do { u32 a_ = A; A = shifted_a(a_ << 1 | (f & CARRY), a_ >> 7, &f, wanted); } while (0)
#define RRA(wanted)  do { u32 a_ = A; A = shifted_a(a_ >> 1 | (f & CARRY) << 7, a_, &f, wanted); } while (0)

/* decimal adjust; decimal_adjust(A | f << 8) gives A << 8 | flags */
#define DAA(wanted) do { u32 v_ = decimal_adjust(A | f << 8); A = v_ >> 8; f = v_ & 255; } while (0)

#define CPL(wanted)                                                                                                    \
    do {                                                                                                               \
        u32 a_ = A ^ 255;                                                                                              \
        A = a_;                                                                                                        \
        if (wanted)                                                                                                    \
            f = (f & (SIGN | ZERO | PARITY | CARRY)) | (a_ & (FLAG_3 | FLAG_5)) | HALF | SUBTRACT;                     \
    } while (0)
#define SCF(wanted)                                                                                                    \
    do {                                                                                                               \
        if (wanted)                                                                                                    \
            f = (f & (SIGN | ZERO | PARITY)) | ((wanted) & (FLAG_3 | FLAG_5) ? A & (FLAG_3 | FLAG_5) : 0) | CARRY;     \
    } while (0)
#define CCF(wanted)                                                                                                    \
    do {                                                                                                               \
        if (wanted)                                                                                                    \
            f = ((f & (SIGN | ZERO | PARITY | CARRY)) ^ CARRY) |                                                       \
                ((wanted) & (FLAG_3 | FLAG_5) ? A & (FLAG_3 | FLAG_5) : 0) | ((wanted) & HALF ? (f & CARRY) << 4 : 0); \
    } while (0)

#define BIT8(value, bit, wanted)                                                                                       \
    do {                                                                                                               \
        u32 v_ = (value);                                                                                              \
        if (wanted) {                                                                                                  \
            u32 r_ = v_ & 1u << (bit);                                                                                 \
            f = (f & CARRY) | ((wanted) & HALF) | (r_ & SIGN & (wanted)) | (v_ & (FLAG_3 | FLAG_5) & (wanted)) |       \
                (((wanted) & (ZERO | PARITY)) && !r_ ? ZERO | PARITY : 0);                                             \
        }                                                                                                              \
    } while (0)

/* flags after IN r,(C) and after LD A,I */
#define INF(value, wanted) do { if (wanted) f = (f & CARRY) | parity_table[value]; } while (0)
#define LDAIR(wanted)                                                                                                  \
    do {                                                                                                               \
        if (wanted)                                                                                                    \
            f = (f & (CARRY | FLAG_3 | FLAG_5)) | (A & SIGN) | (A ? 0 : ZERO) | (IFF2 ? PARITY : 0);                   \
    } while (0)

/* ---- moving ---------------------------------------------------------------------------------------------------------- */

#define PUSHAF() PUSH(A << 8 | f)
#define POPAF()  do { u32 v_ = POP(); A = v_ >> 8; f = v_ & 255; } while (0)
#define EXAF()                                                                                                         \
    do {                                                                                                               \
        u32 v_ = MORE_REGS.af2;                                                                                        \
        MORE_REGS.af2 = A << 8 | f;                                                                                    \
        A = v_ >> 8;                                                                                                   \
        f = v_ & 255;                                                                                                  \
    } while (0)
#define SWAP(one, other) do { u32 v_ = one; one = other; other = v_; } while (0)
#define EXDEHL()         do { u32 v_ = DE, w_ = HL; DE = w_; HL = v_; } while (0)
#define EXX()                                                                                                          \
    do {                                                                                                               \
        SWAP(BC, MORE_REGS.bc2);                                                                                       \
        SWAP(DE, MORE_REGS.de2);                                                                                       \
        SWAP(HL, MORE_REGS.hl2);                                                                                       \
    } while (0)

/* RRD, RLD: four bits of A and the byte at HL turn round */
#define RRD8(wanted)                                                                                                   \
    do {                                                                                                               \
        u32 v_ = RD(HL), a_ = A, r_ = (a_ & 0xF0) | (v_ & 15);                                                         \
        A = r_;                                                                                                        \
        WR(HL, (v_ >> 4 | a_ << 4) & 255);                                                                             \
        if (wanted)                                                                                                    \
            f = (f & CARRY) | parity_table[r_];                                                                        \
    } while (0)
#define RLD8(wanted)                                                                                                   \
    do {                                                                                                               \
        u32 v_ = RD(HL), a_ = A, r_ = (a_ & 0xF0) | v_ >> 4;                                                           \
        A = r_;                                                                                                        \
        WR(HL, (v_ << 4 | (a_ & 15)) & 255);                                                                           \
        if (wanted)                                                                                                    \
            f = (f & CARRY) | parity_table[r_];                                                                        \
    } while (0)

/* LDI and LDD, step = 1 or -1 */
#define COPY_ONE(step, wanted)                                                                                         \
    do {                                                                                                               \
        u32 v_ = RD(HL);                                                                                               \
        WR(DE, v_);                                                                                                    \
        HL += step;                                                                                                    \
        DE += step;                                                                                                    \
        BC--;                                                                                                          \
        if (wanted) {                                                                                                  \
            v_ += A;                                                                                                   \
            f = (f & (SIGN | ZERO | CARRY)) | (v_ & FLAG_3) | (v_ & 2) << 4 | (BC ? PARITY : 0);                       \
        }                                                                                                              \
    } while (0)
#define LDI(wanted) COPY_ONE(1, wanted)
#ifndef GBA
#define LDIR_AT(here, wanted) REPEAT_AT(here, LDI(wanted), BC)
#endif
#define LDD(wanted) COPY_ONE(-1, wanted)

/* CPI and CPD */
#define COMPARE_ONE(step, wanted)                                                                                      \
    do {                                                                                                               \
        u32 v_ = RD(HL), r_ = (A - v_) & 255, h_ = (A ^ v_ ^ r_) & HALF;                                               \
        HL += step;                                                                                                    \
        BC--;                                                                                                          \
        if (wanted) {                                                                                                  \
            u32 n_ = r_ - (h_ ? 1 : 0);                                                                                \
            f = (f & CARRY) | (r_ & SIGN) | (r_ ? 0 : ZERO) | h_ | SUBTRACT | (n_ & FLAG_3) | (n_ & 2) << 4 |          \
                (BC ? PARITY : 0);                                                                                     \
        }                                                                                                              \
    } while (0)
#define CPI(wanted) COMPARE_ONE(1, wanted)
#define CPD(wanted) COMPARE_ONE(-1, wanted)

/* INI, IND, OUTI, OUTD */
#define COUNT_B(wanted)                                                                                                \
    do {                                                                                                               \
        B--;                                                                                                           \
        if (wanted)                                                                                                    \
            f = (f & ~ZERO) | (B ? 0 : ZERO) | SUBTRACT;                                                               \
    } while (0)
#define INPUT_ONE(step, wanted)  do { u32 v_ = IN(C); WR(HL, v_); HL += step; COUNT_B(wanted); } while (0)
#define OUTPUT_ONE(step, wanted) do { u32 v_ = RD(HL); OUT(C, v_); HL += step; COUNT_B(wanted); } while (0)
#define INI(wanted)              INPUT_ONE(1, wanted)
#define IND(wanted)              INPUT_ONE(-1, wanted)
#define OUTI(wanted)             OUTPUT_ONE(1, wanted)
#define OUTD(wanted)             OUTPUT_ONE(-1, wanted)

#endif
