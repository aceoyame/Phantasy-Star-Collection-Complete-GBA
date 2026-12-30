/* z80_machine.h - what the machine around a translated Z80 program needs: the processor from outside.
 * The words of the programs themselves are in z80.h. */
#ifndef Z80_MACHINE_H
#define Z80_MACHINE_H
#include <stdint.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int8_t s8;
typedef int32_t s32;

struct Z80Program;                            /* made by translate.py */

union Pair {
    u16 both;
    struct {
        u8 low, high;                         /* a computer with the high byte first needs them the other way round */
    } half;
};

struct Z80 {
    u8 a, f;
    union Pair bc, de, hl, ix, iy;
    u16 sp, pc;
    u16 af2, bc2, de2, hl2;                   /* the second set */
    u8 interrupt_page, refresh;               /* registers I and R */
    u8 iff1, iff2, interrupt_mode, halted;
    u8 just_enabled;                          /* EI: the next instruction still runs without an interrupt */
};

extern struct Z80 z80;
extern s32 z80_left;
extern const u8 parity_table[256];            /* sign, zero, parity and flags 3 and 5 of every byte */

/* for the tests */
extern unsigned long z80_interpreted;         /* instructions that the interpreter had to run */
extern int z80_only_interpret;
void z80_interpret(void);

/* ---- the machine around the processor ---- */
struct Z80Machine {
    u8 (*read)(u16 address);                  /* for pages without memory, see below */
    void (*write)(u16 address, u8 value);
    u8 (*in)(u8 port);
    void (*out)(u8 port, u8 value);
    int (*interrupt_wanted)(void);
    u32 (*bank)(u32 slot);                    /* number of the bank in slot 1 or 2: 4000-7FFF, 8000-BFFF */
};
extern const struct Z80Machine *z80_machine;
extern const u8 *z80_page[8];                 /* memory in pages of 8 KB; 0: ask the machine */
extern u8 *z80_page_to_write[8];

void z80_reset(const struct Z80Program *program, const struct Z80Machine *machine);
void z80_run(int t_states);                   /* so much more time; the last instruction may take a little longer */
#endif
