/* m68000_cases.c - compares single instructions of the 68000 (m68000_cases.py) in three processors: Musashi, the translated C,
 * and our small interpreter.
 *
 *     m68000_cases IMAGE ROUNDS SEED */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../m68000/m68k.h"
#include "cases.h"

extern const struct M68kProgram cases_program;            /* case number n is function number n */
static const struct M68kProgram no_program;

/* ---- the reference: m68k.h of Musashi has the same name as ours, so its functions are declared here ---- */

enum { REG_D0 = 0, REG_A0 = 8, REG_PC = 16, REG_SR = 17 };
void m68k_init(void);
void m68k_set_cpu_type(unsigned type);
void m68k_pulse_reset(void);
int m68k_execute(int cycles);
unsigned m68k_get_reg(void *context, int reg);
void m68k_set_reg(int reg, unsigned value);

static u16 reference_ram[0x8000];

static u16 *reference_word(unsigned address)
{
    return &reference_ram[(address & 0xFFFF) >> 1];
}

unsigned m68k_read_memory_16(unsigned address)
{
    address &= 0xFFFFFF;
    return is_ram(address) ? *reference_word(address) : address < m68k_rom_size ? m68k_rom[address >> 1] : 0;
}

unsigned m68k_read_memory_8(unsigned address)
{
    return m68k_read_memory_16(address & ~1u) >> (address & 1 ? 0 : 8) & 255;
}

unsigned m68k_read_memory_32(unsigned address)
{
    return m68k_read_memory_16(address) << 16 | m68k_read_memory_16(address + 2);
}

void m68k_write_memory_16(unsigned address, unsigned value)
{
    if (is_ram(address & 0xFFFFFF))
        *reference_word(address) = value;
}

void m68k_write_memory_8(unsigned address, unsigned value)
{
    u16 *word = reference_word(address);

    if (is_ram(address & 0xFFFFFF))
        *word = address & 1 ? (*word & 0xFF00) | (value & 255) : (*word & 255) | (value & 255) << 8;
}

void m68k_write_memory_32(unsigned address, unsigned value)
{
    m68k_write_memory_16(address, value >> 16);
    m68k_write_memory_16(address + 2, value);
}

int reference_interrupt_begins(int level)
{
    (void)level;
    return -1;
}

/* ---- our machine: nothing but RAM and ROM ---- */

static u32 no_bus(u32 address, int size)
{
    (void)address, (void)size;
    return 0;
}

static void no_write(u32 address, int size, u32 value)
{
    (void)address, (void)size, (void)value;
}

static int no_interrupt(void)
{
    return 0;
}

static void never(int level)
{
    (void)level;
}

/* ---- */

static const struct M68kMachine machine = { no_bus, no_write, no_interrupt, never };
static u64 random_state;

static u32 random_number(void)
{
    random_state = random_state * 6364136223846793005ull + 1442695040888963407ull;
    return (u32)(random_state >> 32);
}

/* numbers at which something happens: 0, 1, the largest ones, small ones */
static u32 interesting_number(void)
{
    static const u32 numbers[] = { 0, 1, 0x7F, 0x80, 0xFF, 0x7FFF, 0x8000, 0xFFFF, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0x99, 0x10 };
    u32 r = random_number();

    return r & 1 ? random_number() : r & 2 ? numbers[(r >> 8) % (sizeof numbers / sizeof *numbers)] : (r >> 8) & 0xFF00FF;
}

struct State {
    u32 r[16], pc, status;
    u16 ram[0x8000];
};

static void set_ours(const struct State *s)
{
    for (int i = 0; i < 16; i++)
        *(i < 8 ? &m68k.d[i].all : &m68k.a[i - 8]) = s->r[i];
    m68k.supervisor = 1;
    m68k_set_status(s->status);
    m68k.pc = s->pc;
    memcpy(m68k_ram, s->ram, sizeof m68k_ram);
}

static void get_ours(struct State *s)
{
    for (int i = 0; i < 16; i++)
        s->r[i] = i < 8 ? m68k.d[i].all : m68k.a[i - 8];
    s->status = m68k_status();
    s->pc = m68k.pc & 0xFFFFFF;
    memcpy(s->ram, m68k_ram, sizeof m68k_ram);
}

static void set_reference(const struct State *s)
{
    m68k_set_reg(REG_SR, s->status);
    for (int i = 0; i < 16; i++)
        m68k_set_reg(REG_D0 + i, s->r[i]);
    m68k_set_reg(REG_PC, s->pc);
    memcpy(reference_ram, s->ram, sizeof reference_ram);
}

static void get_reference(struct State *s)
{
    for (int i = 0; i < 16; i++)
        s->r[i] = m68k_get_reg(0, REG_D0 + i);
    s->status = m68k_get_reg(0, REG_SR);
    s->pc = m68k_get_reg(0, REG_PC) & 0xFFFFFF;
    memcpy(s->ram, reference_ram, sizeof reference_ram);
}

/* The manual leaves some flags open: N and V of decimal numbers; N and Z of a division whose result does not fit (the reference
 * also forgets to clear C then). */
static u32 meaningless_flags(const char *text, u32 status)
{
    enum { N = 8, Z = 4, V = 2, C = 1 };

    if (strstr(text, "bcd"))
        return N | V;
    return !strncmp(text, "div", 3) && (status & V) ? N | Z | C : 0;
}

/* Division by zero has an exception; we have none, because no game does it.  And -2^31 / -1 does not fit, but the reference
 * says 0. */
static int is_strange_division(const char *text, const struct State *before, const struct State *after)
{
    if (strncmp(text, "div", 3))
        return 0;
    for (int i = 0; i < 8; i++)
        if (before->r[i] == 0x80000000 && after->r[i] == 0)
            return 1;
    return after->pc < before->pc || after->pc > before->pc + 32;
}

static int differ(const char *who, int number, const struct State *before, const struct State *a, const struct State *b, u32 ignored)
{
    int bad = memcmp(a->r, b->r, sizeof a->r) || a->pc != b->pc || ((a->status ^ b->status) & ~ignored & 0xFFFF);
    int at = -1;

    for (int i = 0; i < 0x8000 && at < 0; i++)
        if (a->ram[i] != b->ram[i])
            at = i;
    if (!bad && at < 0)
        return 0;
    printf("%s differs: %06X  %s\n", who, (unsigned)cases[number].address, cases[number].text);
    for (int i = 0; i < 16; i++)
        if (a->r[i] != b->r[i])
            printf("  %c%d before %08X, right %08X, ours %08X\n", "DA"[i / 8], i % 8, (unsigned)before->r[i], (unsigned)a->r[i], (unsigned)b->r[i]);
    if (a->pc != b->pc)
        printf("  pc right %06X, ours %06X\n", (unsigned)a->pc, (unsigned)b->pc);
    if ((a->status ^ b->status) & ~ignored & 0xFFFF)
        printf("  status before %04X, right %04X, ours %04X\n", (unsigned)before->status, (unsigned)a->status, (unsigned)b->status);
    if (at >= 0)
        printf("  FF%04X right %04X, ours %04X\n", 2 * at, a->ram[at], b->ram[at]);
    return 1;
}

int main(int count, char **words)
{
    static struct State before, right, ours;
    static u16 rom[0x80000];
    int rounds = count > 2 ? atoi(words[2]) : 1, bad = 0, done = 0;
    FILE *file = count > 1 ? fopen(words[1], "rb") : 0;

    if (!file || fread(rom, 2, 0x80000, file) != 0x80000) {
        fprintf(stderr, "usage: m68000_cases IMAGE ROUNDS SEED\n");
        return 2;
    }
    for (int i = 0; i < 0x80000; i++)
        rom[i] = rom[i] << 8 | rom[i] >> 8;
    m68k_rom = rom;
    m68k_rom_size = sizeof rom;
    random_state = count > 3 ? atoi(words[3]) : 1;
    m68k_reset(&no_program, &machine);                  /* so that a call only gives its address */
    m68k_init();
    m68k_set_cpu_type(1);
    m68k_pulse_reset();
    m68k_execute(1);
    for (int i = 0; i < 0x8000; i++)
        before.ram[i] = interesting_number();
    for (int round = 0; round < rounds; round++)
        for (unsigned number = 0; number < sizeof cases / sizeof *cases && bad < 20; number++) {
            for (int i = 0; i < 16; i++) {
                before.r[i] = i < 8 ? interesting_number() : 0xFF0000 | (0x2000 + (random_number() & 0xBFFE));
                if (cases[number].index >> i & 1)
                    before.r[i] = i < 8 ? (u32)(s16)(random_number() & 0x3FE) : before.r[i];
            }
            before.status = 0x2700 | (random_number() & 31);
            before.pc = cases[number].address;
            for (int i = 0; i < 64; i++)                  /* the RAM does not become boring */
                before.ram[random_number() & 0x7FFF] = interesting_number();

            set_reference(&before);
            for (int i = 0; i < cases[number].instructions; i++)
                m68k_execute(1);
            get_reference(&right);
            u32 ignored = meaningless_flags(cases[number].text, right.status);
            if (is_strange_division(cases[number].text, &before, &right))
                continue;

            set_ours(&before);
            m68k.pc = cases_program.function[number](0);
            get_ours(&ours);
            bad += differ("the translation", number, &before, &right, &ours, cases[number].instructions > 1 ? 31 : ignored);

            set_ours(&before);
            for (int i = 0; i < cases[number].instructions; i++)
                m68k_interpret();
            get_ours(&ours);
            bad += differ("the interpreter", number, &before, &right, &ours, ignored);
            memcpy(before.ram, right.ram, sizeof before.ram);
            done++;
        }
    printf("%d comparisons, %d differences\n", done, bad);
    return bad != 0;
}
