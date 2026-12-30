/* m68k.c - runs a translated 68000 program: finds the function for an address, brings interrupts, and does what is too long for
 * m68k.h.  What was not translated runs in interpreter.c. */
#include <stdio.h>
#include "m68k.h"

struct M68000 m68k;
s32 m68k_left;
u32 m68k_done;
u16 m68k_ram[0x8000];
const u16 *m68k_rom;
u32 m68k_rom_size;

static const struct M68kProgram *running;
const struct M68kMachine *m68k_machine;

#define NOT_FOUND 0xFFFFFFFFu

/* ---- places ------------------------------------------------------------------------------------------------------------- */

/* The number of the entry at an address, NOT_FOUND if the translator did not see it.  The memory has only 24 address wires, so
 * the upper eight bits of an address do not count.  But they stay in the program counter, and a call puts them on the stack. */
static u32 find(u32 address)
{
    u32 low = 0, high = running->entries;

    address &= 0xFFFFFF;
    while (low < high) {
        u32 middle = (low + high) / 2;
        if (running->entry_address[middle] < address)
            low = middle + 1;
        else
            high = middle;
    }
    return low < running->entries && running->entry_address[low] == address ? low : NOT_FOUND;
}

static u32 run_entry(u32 entry)
{
    return running->function[running->entry_function[entry]](running->entry_number[entry]);
}

/* Some programs call their library through a list of JMP instructions in the RAM, so that they can exchange a routine. */
static u32 follow_jump_in_ram(u32 address)
{
    enum { JMP_LONG = 0x4EF9 };

    while (is_ram(address) && RW(address) == JMP_LONG && find(address) == NOT_FOUND) {
        address = RL(address + 2);
        TIME(12, 1);
    }
    return address;
}

u32 m68k_go(u32 address)
{
    address = follow_jump_in_ram(address);
    u32 entry = find(address);

    return entry == NOT_FOUND ? address : run_entry(entry);
}

/* ---- status register, exceptions, interrupts --------------------------------------------------------------------------------- */

u32 m68k_status(void)
{
    return m68k.supervisor << 13 | m68k.interrupt_mask << 8 | FLAG_X << 4 | FLAG_N << 3 | FLAG_Z << 2 | FLAG_V << 1 | FLAG_C;
}

void m68k_set_status(u32 value)
{
    int supervisor = value >> 13 & 1;

    if (supervisor != m68k.supervisor) {
        EXCHANGE(SP, m68k.other_stack);
        m68k.supervisor = supervisor;
    }
    m68k.interrupt_mask = value >> 8 & 7;
    SET_FLAGS(value);
}

u32 m68k_exception(int vector, u32 return_address)
{
    u32 status = m68k_status();

    m68k_set_status(status | 0x2000);
    PUSH_L(return_address);
    PUSH_W(status);
    return RL(4 * vector);
}

u32 m68k_return_from_exception(void)
{
    u32 status = POP_W(), address = POP_L();

    m68k_set_status(status);
    return address;
}

int m68k_interrupt_waits(void)
{
    return m68k_machine->interrupt_level() > m68k.interrupt_mask;
}

static void begin_interrupt(void)
{
    enum { FIRST_INTERRUPT_VECTOR = 24 };
    int level = m68k_machine->interrupt_level();

    m68k.waits = 0;
    m68k.pc = m68k_exception(FIRST_INTERRUPT_VECTOR + level, m68k.pc);
    m68k.interrupt_mask = level;
    m68k_left -= 44;
    m68k_machine->interrupt_begins(level);
}

u32 m68k_unknown_instruction(u32 address)
{
    enum { ILLEGAL_INSTRUCTION = 4 };

    fprintf(stderr, "no instruction of the 68000 at %06X\n", (unsigned)address);
    return m68k_exception(ILLEGAL_INSTRUCTION, address);
}

/* ---- running ------------------------------------------------------------------------------------------------------------------- */

void m68k_reset(const struct M68kProgram *program, const struct M68kMachine *machine)
{
    static const struct M68000 zero;

    running = program;
    m68k_machine = machine;
    m68k = zero;
    m68k.supervisor = 1;
    m68k.interrupt_mask = 7;
    SP = RL(0);
    m68k.pc = RL(4);
    m68k_left = 0;
}

void m68k_run(int cycles)
{
    for (m68k_left += cycles; m68k_left > 0;) {
        if (m68k_interrupt_waits())
            begin_interrupt();
        if (m68k.waits) {
            m68k_left = 0;
            break;
        }
        u32 entry = find(m68k.pc);
        if (entry == NOT_FOUND)
            m68k_interpret();
        else
            m68k.pc = run_entry(entry);
    }
}

/* ---- arithmetic ------------------------------------------------------------------------------------------------------------------ */

static u32 finish_division(u32 number, u32 quotient, u32 rest, int fits, u32 wanted)
{
    if (wanted & WANT_C)
        FLAG_C = 0;
    if (wanted & WANT_V)
        FLAG_V = !fits;
    if (!fits)                                /* the register keeps its number */
        return number;
    if (wanted & WANT_N)
        FLAG_N = quotient >> 15 & 1;
    if (wanted & WANT_Z)
        FLAG_Z = (quotient & 0xFFFF) == 0;
    return rest << 16 | (quotient & 0xFFFF);
}

u32 m68k_divide_unsigned(u32 number, u32 by, u32 wanted)
{
    if (!by)                                  /* the original would run into an exception; none of the games does it */
        return number;
    return finish_division(number, number / by, number % by, number / by < 0x10000, wanted);
}

u32 m68k_divide_signed(u32 number, u32 by, u32 wanted)
{
    s64 a = (s32)number, b = (s16)by;

    if (!b)
        return number;
    s64 quotient = a / b;
    return finish_division(number, (u32)quotient, (u32)(a % b), quotient == (s16)quotient, wanted);
}

/* Two digits per byte.  Z stays 0 if it was.  N and V mean nothing here. */
u32 m68k_add_decimal(u32 a, u32 b)
{
    u32 low = (a & 15) + (b & 15) + FLAG_X, sum = (a & 0xF0) + (b & 0xF0) + low + (low > 9 ? 6 : 0);

    FLAG_X = FLAG_C = sum > 0x99;
    sum = (FLAG_C ? sum - 0xA0 : sum) & 255;
    FLAG_Z &= sum == 0;
    FLAG_N = sum >> 7;
    FLAG_V = 0;
    return sum;
}

u32 m68k_subtract_decimal(u32 a, u32 b)
{
    int low = (int)(a & 15) - (int)(b & 15) - FLAG_X, difference = (int)(a & 0xF0) - (int)(b & 0xF0) + low;

    if (low < 0 || low > 9)
        difference -= 6;
    FLAG_X = FLAG_C = difference < 0 || difference > 0x99;
    u32 r = (FLAG_C ? difference + 0xA0 : difference) & 255;
    FLAG_Z &= r == 0;
    FLAG_N = r >> 7;
    FLAG_V = 0;
    return r;
}

/* 100 - value - X: 9Ah is 99 + 1 without the carry between the digits. */
u32 m68k_negate_decimal(u32 value)
{
    u32 r = (0x9A - value - FLAG_X) & 255;

    FLAG_X = FLAG_C = r != 0x9A;
    FLAG_N = r >> 7;
    FLAG_V = 0;
    if (r == 0x9A)
        return value;
    if ((r & 15) == 10)
        r = (r + 6) & 255;
    FLAG_Z &= r == 0;
    return r;
}
