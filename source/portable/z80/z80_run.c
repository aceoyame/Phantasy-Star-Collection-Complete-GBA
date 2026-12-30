/* z80_run.c - runs a translated program: finds the function for a place, and interprets what is not translated. */
#include "z80.h"

struct Z80 z80;
s32 z80_left;
static const struct Z80Program *running;
const struct Z80Machine *z80_machine;
const u8 *z80_page[8];
u8 *z80_page_to_write[8];
unsigned long z80_interpreted;
int z80_only_interpret;

#define NOT_FOUND 0xFFFFFFFFu

/* ---- places ---- */

u32 z80_far(u32 address)
{
    u32 slot = address >> 14;

    return slot == 1 || slot == 2 ? z80_machine->bank(slot) << 16 | address : address;
}

/* The number of the entry at a place, NOT_FOUND if the translator did not see it. */
static u32 find(u32 place)
{
    u32 bank = place >> 16, address = place & 0xFFFF;

    if (z80_only_interpret || bank >= running->banks)
        return NOT_FOUND;
    u32 low = running->first_entry[bank], end = running->first_entry[bank + 1], high = end;
    while (low < high) {
        u32 middle = (low + high) / 2;
        if (running->entry_address[middle] < address)
            low = middle + 1;
        else
            high = middle;
    }
    return low < end && running->entry_address[low] == address ? low : NOT_FOUND;
}

static u32 run_entry(u32 entry)
{
    return running->function[running->entry_function[entry]](running->entry_number[entry]);
}

/* A jump or call whose target is only known now.  The depth is limited, because a program may jump like that for ever. */
u32 z80_go(u32 address)
{
    static int depth;
    u32 place = z80_far(address & 0xFFFF), entry = find(place);

    if (entry == NOT_FOUND || depth >= 12)
        return place;
    depth++;
    place = run_entry(entry);
    depth--;
    return place;
}

/* ---- the interpreter ---- */

u32 decimal_adjust(u32 a_and_flags)
{
    u32 a = a_and_flags & 255, f = a_and_flags >> 8, carry = f & CARRY, correction = 0, half;

    if ((a & 15) > 9 || (f & HALF))
        correction = 6;
    if (a > 0x99 || carry) {
        correction |= 0x60;
        carry = CARRY;
    }
    if (f & SUBTRACT) {
        half = (f & HALF) && (a & 15) < 6;
        a -= correction;
    } else {
        half = (a & 15) > 9;
        a += correction;
    }
    a &= 255;
    return a << 8 | parity_table[a] | carry | (f & SUBTRACT) | (half ? HALF : 0);
}

#define PC z80.pc
#include "interpreter.inc"

/* One instruction, then an interrupt if one was waiting before it. */
void z80_interpret(void)
{
    int interrupt = z80_machine->interrupt_wanted();

    z80.just_enabled = 0;
    z80_interpreted++;
    if (z80.halted) {
        left -= 4;
        REFRESH(1);
    } else
        interpret_one();
    if (interrupt && IFF1 && !z80.just_enabled) {
        z80.halted = 0;
        IFF1 = IFF2 = 0;
        REFRESH(1);
        left -= 13;
        PUSH(PC);
        PC = 0x38;
    }
}

void z80_reset(const struct Z80Program *program, const struct Z80Machine *machine)
{
    static const struct Z80 zero;

    running = program;
    z80_machine = machine;
    z80 = zero;
    A = F = 0xFF;
    SP = 0xFFFF;
    left = 0;
}

/* The processor waits.  Nothing that could wake it up happens before the time slice is over. */
static void stay_halted(void)
{
    int steps = (left + 3) / 4;

    left -= 4 * steps;
    REFRESH(steps);
}

void z80_run(int t_states)
{
    left += t_states;
    while (left > 0) {
        int interrupt = IFF1 && z80_machine->interrupt_wanted();
        if (z80.halted && !interrupt) {
            stay_halted();
            break;
        }
        u32 entry = interrupt ? NOT_FOUND : find(z80_far(PC));
        if (entry == NOT_FOUND) {
            z80_interpret();
            continue;
        }
        u32 place = run_entry(entry);
        PC = place;
        if (place & STOPPED)
            while (left > 0)
                z80_interpret();
    }
}
