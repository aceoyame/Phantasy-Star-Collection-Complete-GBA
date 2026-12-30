/* machine_gba.h - the machine part of z80.h for the GBA, inside the 8-bit engine of the collection.
 *
 * The registers of the Z80 are in the engine's own record.  So the engine's interpreter ("the core") can go on at any
 * instruction, and it does so wherever the exact time matters: ports, LD A,R, interrupts, and the last instructions of a time
 * slice.  The program itself is Thumb code in the cartridge.
 *
 * Registers of the GBA that have a fixed meaning in all of this code:
 *     r6          left, the T states that are left
 *     r7          regs, the record below
 *     r8          context, the address of the engine's record; the page table of the Z80 is at its beginning
 * r9 to r11 are not used by the compiler either: it hardly can, and so they need not be saved. */
#ifndef MACHINE_GBA_H
#define MACHINE_GBA_H

/* ---- the engine's record; the offsets are those of its z80a.h ---- */

#define CONTEXT           0x030040D0u
#define CONTEXT8(offset)  (*(volatile u8 *)(CONTEXT + (offset)))
#define CONTEXT32(offset) (*(volatile u32 *)(CONTEXT + (offset)))
enum {
    CONTEXT_SECOND_SET = 0x120,               /* struct MoreRegisters */
    CONTEXT_CORE_TABLE = 0x148,               /* the core's table with one address per opcode */
    CONTEXT_I = 0x150,
    CONTEXT_R = 0x151,
    CONTEXT_MODE = 0x152,
    CONTEXT_IFF1 = 0x153,
    CONTEXT_IFF2 = 0x154,
    CONTEXT_HALTED = 0x155,
    CONTEXT_INTERRUPT = 0x156,                /* the video chip wants one */
    CONTEXT_CHECK = 0x159,                    /* after EI the core wants to look for an interrupt behind the next instruction */
    CONTEXT_R_HIGH = 0x15A,
    CONTEXT_REGISTERS = 0x15C,                /* struct Registers */
    CONTEXT_FAST_READS = 0x1C0,               /* counts how often a port was read; the engine finds waiting loops with it */
    CONTEXT_PARITY = 0x200,
    CONTEXT_IS_FAST_PORT = 0x600,             /* one byte per port: its value stands ready in the next table */
    CONTEXT_PORT_VALUE = 0x700
};

/* A store into the memory of the Z80 program cannot change one of its registers.  The compiler only believes that if both have
 * types of their own, therefore these enumerations. */
typedef enum __attribute__((packed)) { REGISTER8_LOW = 0, REGISTER8_HIGH = 0xFF } register8;
typedef enum __attribute__((packed)) { REGISTER16_LOW = 0, REGISTER16_HIGH = 0xFFFF } register16;
typedef enum __attribute__((packed)) { MEMORY8_LOW = 0, MEMORY8_HIGH = 0xFF } memory8;
typedef enum __attribute__((packed)) { MEMORY16_LOW = 0, MEMORY16_HIGH = 0xFFFF } memory16;

union Pair {
    register16 both;
    struct {
        register8 low, high;
    } half;
};

struct Registers {
    s32 budget, left_before_port;
    register8 a, a_unused[3];
    register8 f, f_unused[3];
    union Pair bc;
    u16 bc_unused;
    union Pair de;
    u16 de_unused;
    union Pair hl;
    u16 hl_unused;
    register16 pc;
    u16 pc_unused;
    register16 sp;
    u16 sp_unused;
};

struct MoreRegisters {
    union Pair ix;
    u16 ix_unused;
    union Pair iy;
    u16 iy_unused;
    u32 sp_while_c_runs, af2, bc2, de2, hl2;
};

/* apcs-gnu, which makes the code smaller, rounds the size of a structure up to four bytes if one does not forbid it. */
_Static_assert(sizeof(union Pair) == 2 && sizeof(struct Registers) == 0x24, "the record of the engine has another form");

register s32 left asm("r6");
register struct Registers *regs asm("r7");
register u32 context asm("r8");
#define REGS      (*regs)
#define MORE_REGS (*(struct MoreRegisters *)(CONTEXT + CONTEXT_SECOND_SET))
#define RECORD8(offset)  (*(volatile u8 *)(context + (offset)))        /* the same as CONTEXT8, but from the register */
#define RECORD32(offset) (*(volatile u32 *)(context + (offset)))

/* ---- memory ---- */

#define PROGRAM_RAM 0x02015ADCu               /* C000-DFFF, and again at E000-FFFF */
extern memory8 program_memory[1];             /* stands for all memory of the Z80 in the lists below */

/* One page for each kilobyte; the address is added as it is. */
INLINE u32 fast_read(u32 address)
{
    const memory8 *page = *(const memory8 *const *)(context + (address >> 10) * 4);
    return page[address];
}

/* The helpers of core.s keep all registers but the ones named here. */
INLINE void fast_write(u32 address, u32 value)
{
    register u32 r0 asm("r0") = address;
    register u32 r1 asm("r1") = value;
    asm volatile("bl z80_write_byte" : "+l"(r0), "+l"(r1), "+m"(program_memory[0]) : : "r2", "r3", "ip", "lr", "cc", "memory");
}

INLINE void PUSH(u32 value)
{
    register u32 r0 asm("r0") = value;
    asm volatile("bl z80_push" : "+l"(r0), "+m"(program_memory[0]), "+m"(regs->sp) : : "r1", "r2", "r3", "ip", "lr", "cc");
}

INLINE u32 POP_FAR(void)
{
    register u32 r0 asm("r0");
    asm volatile("bl z80_return" : "=l"(r0), "+m"(regs->sp) : "m"(program_memory[0]) : "r1", "r2", "r3", "ip", "lr", "cc");
    return r0;
}

u32 z80_pop(void);
#define POP() z80_pop()

/* A variable of the program: an address that is known now, in RAM and not a bank register. */
#define IS_VARIABLE(address) (__builtin_constant_p(address) && (address) >= 0xC000 && (address) < 0xFFFC)
#define VARIABLE8(address)   (*(memory8 *)(PROGRAM_RAM + ((address) & 0x1FFF)))
#define VARIABLE16(address)  (*(memory16 *)(PROGRAM_RAM + ((address) & 0x1FFF)))

u32 z80_read16(u32 address);
void z80_write16(u32 address, u32 value);

INLINE u32 RD(u32 address)
{
    return IS_VARIABLE(address) ? VARIABLE8(address) : fast_read(address & 0xFFFF);
}

INLINE void WR(u32 address, u32 value)
{
    if (IS_VARIABLE(address))
        VARIABLE8(address) = (memory8)value;
    else
        fast_write(address & 0xFFFF, value);
}

INLINE u32 RD16(u32 address)
{
    return IS_VARIABLE(address) && !(address & 1) ? VARIABLE16(address) : z80_read16(address);
}

INLINE void WR16(u32 address, u32 value)
{
    if (IS_VARIABLE(address) && !(address & 1) && address != 0xFFFA)
        VARIABLE16(address) = (memory16)value;
    else
        z80_write16(address, value);
}

#define parity_table ((const u8 *)(CONTEXT + CONTEXT_PARITY))
u32 decimal_adjust(u32 a_and_flags);

/* ---- places ---- */

u32 z80_far(u32 address);
u32 z80_go(u32 address);
#define FAR(address)     (__builtin_constant_p(address) && ((address) < 0x4000 || (address) >= 0xC000) ? (address) : z80_far(address))
#define GO(address)      z80_go(address)
#define HALTED_AT(place) ((place) | STOPPED)

/* ---- time, ports, interrupts ---- */

#define IFF1                 CONTEXT8(CONTEXT_IFF1)
#define IFF2                 CONTEXT8(CONTEXT_IFF2)
#define IM(mode)             CONTEXT8(CONTEXT_MODE) = (mode)
#define REGISTER_I           CONTEXT8(CONTEXT_I)
#define REFRESH(steps)       ((void)0)
#define SET_REFRESH(value)   (CONTEXT8(CONTEXT_R) = (value), CONTEXT8(CONTEXT_R_HIGH) = (value) & 0x80)
#define RESTORE_INTERRUPTS() IFF1 = IFF2
#define ENABLE_INTERRUPTS(place)                                                                                       \
    IFF1 = IFF2 = 1;                                                                                                   \
    if (CONTEXT8(CONTEXT_INTERRUPT))                                                                                   \
    return (place) | AFTER_EI
#define AFTER_EI             0x02000000u
#define WAITING()            left = 0

/* A slice may end a few instructions too late.  So it always ends at a check, and the next one can begin with native code. */
#define CHECK(check, t_states)                                                                                         \
    if (left <= 0) {                                                                                                   \
        number = check;                                                                                                \
        goto stop;                                                                                                     \
    }

/* Runs one instruction in the core.  Returns the place where the program goes on. */
u32 z80_core_step(u32 here);
#define PORT_AT(here, after, t_states, operation)                                                                      \
    {                                                                                                                  \
        u32 place = z80_core_step(here);                                                                               \
        if (place != (after))                                                                                          \
            return place;                                                                                              \
        f = F;                                                                                                         \
    }

/* A place where the engine has an instruction of its own that does the work of the whole loop; phantasy_star_1.machine. */
u32 z80_engine_loop(u32 here);
#define MACHINE_AT(here)                                                                                               \
    if (left <= 0)                                                                                                     \
        return (here) | STOPPED;                                                                                       \
    u32 place = z80_engine_loop(here)

/* IN A,(n).  Most of them ask for the buttons, again and again. */
u32 z80_port_to_a(u32 here, u32 port, u32 t_states);
#ifdef PORT_LISTS_IN_RECORD                   /* not in Phantasy Star I, see find_port_lists() in runtime.c */
#define PORT_TO_A_AT(here, after, t_states, port)                                                                      \
    if (((port) & 0xC1) != 0x40 && RECORD8(CONTEXT_IS_FAST_PORT + (port))) {                                           \
        A = RECORD8(CONTEXT_PORT_VALUE + (port));                                                                      \
        RECORD32(CONTEXT_FAST_READS)++;                                                                                \
        left -= (t_states);                                                                                            \
    } else {                                                                                                           \
        u32 place = z80_core_step(here);                                                                               \
        if (place != (after))                                                                                          \
            return place;                                                                                              \
    }
#else
#define PORT_TO_A_AT(here, after, t_states, port)                                                                      \
    {                                                                                                                  \
        u32 place = z80_port_to_a(here, port, t_states);                                                               \
        if (place != (after))                                                                                          \
            return place;                                                                                              \
    }
#endif

/* OUT (n),A and OUT (C),r go to the engine's own routine; core.s */
void z80_port_out(u32 port, u32 value);
#define OUT_AT(here, after, t_states, port, value)                                                                     \
    {                                                                                                                  \
        z80_port_out(port, value);                                                                                     \
        left -= (t_states);                                                                                            \
    }

#define OUTI_AT(here, after, t_states, wanted)                                                                         \
    {                                                                                                                  \
        z80_port_out(C, RD(HL));                                                                                       \
        HL++;                                                                                                          \
        COUNT_B(wanted);                                                                                               \
        left -= (t_states);                                                                                            \
    }

/* some OUTI behind each other */
void z80_output_run(u32 count);
#define OUTPUT_RUN(count, t_states)                                                                                    \
    z80_output_run(count);                                                                                             \
    left -= (t_states)

/* OTIR: returns 1 if the time was over before the end */
u32 z80_output_block(void);
#define OTIR_AT(here, after, operation, again)                                                                         \
    {                                                                                                                  \
        if (z80_output_block())                                                                                        \
            return (here) | STOPPED;                                                                                   \
        f = F;                                                                                                         \
    }

/* A loop that only sends bytes from memory to the picture chip.  Returns how many of them had time. */
u32 z80_output_loop(u32 from, u32 count, u32 t_states);
#define OUTPUT_LOOP(here, pointer, counter, limit, t_states, last_one_shorter)                                         \
    {                                                                                                                  \
        u32 count = (counter) ? (u32)(counter) : (limit), done = z80_output_loop(pointer, count, t_states);            \
        pointer += done;                                                                                               \
        counter = count - done;                                                                                        \
        if (done < count)                                                                                              \
            return (here) | STOPPED;                                                                                   \
        left += (last_one_shorter);                                                                                    \
    }

/* INIR stays at its address until it is done. */
#define PORT_REPEAT_AT(here, after, operation, again)                                                                  \
    {                                                                                                                  \
        u32 place;                                                                                                     \
        do                                                                                                             \
            place = z80_core_step(here);                                                                               \
        while (place == (here) && left > 0);                                                                           \
        if (place != (after))                                                                                          \
            return place;                                                                                              \
        f = F;                                                                                                         \
    }

/* LDIR: returns 1 if the time was over before the end */
u32 z80_copy_block(void);
#define LDIR_AT(here, operation)                                                                                       \
    {                                                                                                                  \
        if (z80_copy_block())                                                                                          \
            return (here) | STOPPED;                                                                                   \
        f = F;                                                                                                         \
    }

/* a program that is not translated with the real port instructions never gets here */
#define IN(port)         0
#define OUT(port, value) ((void)(value))
#define GET_REFRESH()    0

#endif
