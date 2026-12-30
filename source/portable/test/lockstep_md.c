/* lockstep_md.c - the original 68000 program in a reference processor (Musashi) and the translated one, with the same random
 * buttons.
 *
 *     lockstep_md COLLECTION.gba GAME FRAMES SEED [--keys "KEYS..."] [--places FILE] [--every-line] [--interpreter]
 *
 * The translation runs first, one line of the picture at a time, and everything that passes between it and the machine is written
 * down: what it reads from and writes to the video chip, the controller and so on, and when it was interrupted.  Then the reference
 * runs as many instructions.  It gets the same answers and interrupts, and it has to do the same accesses in the same order.  After
 * every line all registers have to be equal, after every frame the whole RAM.
 *
 * Two things may differ:
 *     the flags                   The translation leaves out those that nobody reads.  If one of them did matter, a jump or a
 *                                 result would soon be different.  An interrupt puts them on the stack.
 *     bits 24 to 31 of addresses  The 68000 has only 24 address wires.  If a program jumps to FFFF1234 instead of 00FF1234, its
 *                                 return addresses on the stack look like that, too; ours are always 00FF1234.
 * Such a byte in the RAM is not compared until somebody writes to it again.
 *
 *     --keys "WORDS"    presses these buttons first (words as in keys.h)
 *     --places FILE     adds every address that the program jumped to; translate.py wants to know them
 *     --every-line      compares the RAM after every line, to find the place of a difference
 *     --interpreter     runs our interpreter instead of the translation */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../megadrive/megadrive.h"
#include "../collection/adventures.h"
#include "../collection/collection.h"
#include "../collection/megadrive_games.h"
#include "keys.h"

/* ---- Musashi: its header has the same name as ours, so its functions are declared here ---- */

enum { REG_D0 = 0, REG_A0 = 8, REG_PC = 16, REG_SR = 17 };
void m68k_init(void);
void m68k_set_cpu_type(unsigned type);
void m68k_pulse_reset(void);
int m68k_execute(int cycles);
void m68k_set_irq(unsigned level);
unsigned m68k_get_reg(void *context, int reg);

/* ---- what passed between the translation and the machine ---- */

enum Kind { READ, WRITE, INTERRUPT };
struct Access {
    enum Kind kind;
    u32 address, value, instructions;         /* INTERRUPT: address = level */
    int size;
};

enum { MOST_ACCESSES = 1 << 20 };
static struct Access accesses[MOST_ACCESSES];
static int count, next;                       /* written; read by the reference */
static int bad;

static void note(enum Kind kind, u32 address, int size, u32 value)
{
    struct Access *a = &accesses[count];

    if (count == MOST_ACCESSES) {
        fprintf(stderr, "too many accesses in one line\n");
        exit(2);
    }
    count++;
    a->kind = kind, a->address = address, a->size = size, a->value = value, a->instructions = m68k_done;
}

static u32 noted_read(u32 address, int size)
{
    u32 value = md_read(address, size);

    note(READ, address, size, value);
    return value;
}

static void noted_write(u32 address, int size, u32 value)
{
    note(WRITE, address, size, value);
    md_write(address, size, value);
}

static void noted_interrupt(int level)
{
    note(INTERRUPT, level, 0, 0);
    md_interrupt_begins(level);
}

/* ---- the reference and its memory ---- */

static u16 reference_ram[0x8000];
static u8 does_not_count[0x10000];            /* bytes of the RAM, see above */
static u32 reference_done;
static int second_half;                       /* MOVEM writes long words in two halves, the lower one first */

static const struct Access *expected(enum Kind kind, u32 address, int size)
{
    const struct Access *a = &accesses[next];

    if (next < count && a->kind == kind && a->address == address && a->size == size) {
        next++;
        return a;
    }
    if (!bad) {
        printf("the original %s %d bytes at %06X near %06X; ", kind == READ ? "reads" : "writes", size, (unsigned)address,
               m68k_get_reg(0, REG_PC));
        if (next < count)
            printf("the translation %s %d bytes at %06X\n", a->kind == READ ? "reads" : a->kind == WRITE ? "writes" : "is interrupted,",
                   a->size, (unsigned)a->address);
        else
            printf("the translation does nothing\n");
    }
    bad = 1;
    return 0;
}

/* The cartridge of IV switches between a part of its ROM and the save memory.  What was there when the translation read? */
static int reads_rom(u32 address, int size)
{
    static u32 size_of_rom;

    if (!size_of_rom || m68k_rom_size > size_of_rom)
        size_of_rom = m68k_rom_size;
    if (address >= size_of_rom)
        return 0;
    return address < 0x200000 || next >= count || accesses[next].kind != READ || accesses[next].address != address ||
           accesses[next].size != size;
}

static u32 reference_read(u32 address, int size)
{
    address &= 0xFFFFFF;
    if (is_ram(address)) {
        if (size == 1)
            return M68K_BYTE(reference_ram, address & 0xFFFF);
        u32 word = reference_ram[(address & 0xFFFF) >> 1];
        return size == 2 ? word : word << 16 | reference_ram[((address + 2) & 0xFFFF) >> 1];
    }
    if (reads_rom(address, size)) {
        const u16 *word = m68k_rom + (address >> 1);
        return size == 1 ? M68K_BYTE(m68k_rom, address) : size == 2 ? word[0] : (u32)word[0] << 16 | word[1];
    }
    const struct Access *a = expected(READ, address, size);
    return a ? a->value : 0;
}

static void reference_write(u32 address, int size, u32 value)
{
    address &= 0xFFFFFF;
    value &= size == 4 ? 0xFFFFFFFFu : (1u << 8 * size) - 1;
    if (!is_ram(address)) {
        const struct Access *a = expected(WRITE, address, size);
        if (a && a->value != value && !bad) {
            printf("the original writes %X to %06X near %06X, the translation %X\n", (unsigned)value, (unsigned)address,
                   m68k_get_reg(0, REG_PC), (unsigned)a->value);
            bad = 1;
        }
        return;
    }
    for (int i = 0; i < size; i++) {
        u32 at = (address + i) & 0xFFFF;
        M68K_BYTE(reference_ram, at) = value >> 8 * (size - 1 - i);
        does_not_count[at] = 0;
    }
    if (is_ram(size == 4 ? value : size == 2 && second_half ? value << 16 : 0))
        does_not_count[address & 0xFFFF] = 1;
    second_half ^= size == 2;
}

unsigned m68k_read_memory_8(unsigned address)
{
    return reference_read(address, 1);
}

unsigned m68k_read_memory_16(unsigned address)
{
    return reference_read(address, 2);
}

unsigned m68k_read_memory_32(unsigned address)
{
    return reference_read(address, 4);
}

void m68k_write_memory_8(unsigned address, unsigned value)
{
    reference_write(address, 1, value);
}

void m68k_write_memory_16(unsigned address, unsigned value)
{
    reference_write(address, 2, value);
}

void m68k_write_memory_32(unsigned address, unsigned value)
{
    reference_write(address, 4, value);
}

int reference_interrupt_begins(int level)
{
    (void)level;
    m68k_set_irq(0);
    second_half = 1;                          /* first comes the status register, a single word */
    return -1;                                /* the usual vector */
}

/* ---- running the reference ---- */

static u8 place_seen[0x1000000 / 2];

static void step_reference(void)
{
    u32 before = m68k_get_reg(0, REG_PC) & 0xFFFFFF, op = reference_read(before, 2);

    second_half = 0;
    m68k_execute(1);
    reference_done++;
    u32 after = m68k_get_reg(0, REG_PC) & 0xFFFFFF;
    if ((op & 0xFF00) == 0x6100 || (op & 0xFFC0) == 0x4E80)          /* BSR, JSR */
        does_not_count[m68k_get_reg(0, REG_A0 + 7) & 0xFFFF] = 1;
    if (after - before - 1 > 9 && op != 0x4E73)           /* a jump, but not the return from an interrupt */
        place_seen[after / 2] = 1;
}

/* Returns 0 if the translation has just been interrupted: then the two are not at the same place. */
static int run_reference(void)
{
    while (reference_done != m68k_done && !bad) {
        const struct Access *a = &accesses[next];
        if (next < count && a->kind == INTERRUPT && a->instructions == reference_done) {
            next++;
            m68k_set_irq(a->address);
            u32 stack = m68k_get_reg(0, REG_A0 + 7) - 6;
            m68k_execute(1);
            does_not_count[(stack + 1) & 0xFFFF] = does_not_count[(stack + 2) & 0xFFFF] = 1;
            reference_done++;
        } else
            step_reference();
    }
    if (next < count && accesses[next].kind == INTERRUPT)
        return 0;
    if (next < count && !bad) {
        printf("the translation %s %d bytes at %06X, the original does not\n", accesses[next].kind == READ ? "reads" : "writes",
               accesses[next].size, (unsigned)accesses[next].address);
        bad = 1;
    }
    return 1;
}

/* ---- comparing ---- */

static int is_same_place_in_ram(u32 a, u32 b)
{
    return is_ram(a) && ((a ^ b) & 0xFFFFFF) == 0;
}

static void compare_registers(void)
{
    enum { WITHOUT_FLAGS = 0xFF00 };

    for (int i = 0; i < 16; i++) {
        u32 right = m68k_get_reg(0, REG_D0 + i), ours = i < 8 ? m68k.d[i].all : m68k.a[i - 8];
        if (right != ours && !(i >= 8 && is_same_place_in_ram(right, ours))) {
            printf("  %c%d: original %08X, translation %08X\n", "DA"[i / 8], i % 8, (unsigned)right, (unsigned)ours);
            bad = 1;
        }
    }
    if ((m68k_get_reg(0, REG_PC) & 0xFFFFFF) != (m68k.pc & 0xFFFFFF)) {
        printf("  pc: original %06X, translation %06X\n", m68k_get_reg(0, REG_PC) & 0xFFFFFF, (unsigned)m68k.pc & 0xFFFFFF);
        bad = 1;
    }
    if ((m68k_get_reg(0, REG_SR) ^ m68k_status()) & WITHOUT_FLAGS) {
        printf("  status: original %04X, translation %04X\n", m68k_get_reg(0, REG_SR), (unsigned)m68k_status());
        bad = 1;
    }
}

static void compare_ram(void)
{
    if (!memcmp(reference_ram, m68k_ram, sizeof m68k_ram))
        return;
    for (u32 at = 0, shown = 0; at < 0x10000 && shown < 8; at++) {
        u8 right = M68K_BYTE(reference_ram, at), ours = M68K_BYTE(m68k_ram, at);
        if (right != ours && !does_not_count[at]) {
            printf("  FF%04X: original %02X, translation %02X\n", (unsigned)at, right, ours);
            bad = 1;
            shown++;
        }
    }
}

/* ---- buttons ---- */

static unsigned long long random_seed;

static unsigned random_number(unsigned limit)
{
    random_seed = random_seed * 6364136223846793005ull + 1442695040888963407ull;
    return (random_seed >> 33) % limit;
}

static unsigned random_buttons(void)
{
    static const unsigned all[8] = { 1, 1, 1, 2, 16, 32, 64, 128 };       /* A B right left up down of the GBA */
    static int frames_left;
    static unsigned buttons;

    if (frames_left-- > 0)
        return buttons;
    frames_left = buttons ? 2 + random_number(20) : 2 + random_number(6);
    buttons = buttons ? 0 : random_number(60) ? all[random_number(8)] : 8;
    return buttons;
}

static unsigned next_buttons(char **words, int word_count)
{
    static int word = -1, left;
    static struct Keys keys;

    while (left == 0 && ++word < word_count) {
        keys = read_keys(words[word]);
        left = keys.hold + keys.wait;
    }
    if (word >= word_count)
        return random_buttons();
    return left-- > keys.wait ? keys.buttons : 0;
}

/* ---- */

static uint8_t *read_file(const char *path, size_t size)
{
    FILE *file = fopen(path, "rb");
    uint8_t *data = malloc(size);

    if (!file || fread(data, 1, size, file) != size) {
        fprintf(stderr, "%s cannot be read\n", path);
        exit(2);
    }
    fclose(file);
    return data;
}

static void write_places(const char *path)
{
    FILE *file = fopen(path, "a");

    for (u32 at = 0; at < sizeof place_seen; at++)
        if (place_seen[at])
            fprintf(file, "%06x\n", (unsigned)at * 2);
    fclose(file);
}

static enum Controller controller;

/* Starts a game by its name.  Returns its translated program, 0 if there is no such game. */
static const struct M68kProgram *start_game(const char *name)
{
    static const char *const adventures[ADVENTURES] = { "anne", "rudger", "kinds", "shilka", "amia", "huey", "eusis", "nei" };
    static const char *const originals[MEGADRIVE_GAMES] = { "psii", "psiii", "psiv" };

    for (int i = 0; i < ADVENTURES; i++)
        if (!strcmp(name, adventures[i]) && adventure_programs[i]) {
            adventure_start(i);
            return adventure_programs[i];
        }
    for (int i = 0; i < MEGADRIVE_GAMES; i++)
        if (!strcmp(name, originals[i]) && megadrive_games[i].image) {
            megadrive_start(i);
            controller = megadrive_games[i].controller;
            return megadrive_games[i].program;
        }
    return 0;
}

int main(int word_count, char **words)
{
    static const struct M68kMachine machine = { noted_read, noted_write, md_interrupt_level, noted_interrupt };
    static const struct M68kProgram nothing;
    const struct M68kProgram *program = 0;
    char *keys[256];
    const char *places = 0;
    int key_count = 0, every_line = 0, interpret = 0;

    if (word_count > 4) {
        collection_use_rom(read_file(words[1], COLLECTION_SIZE));
        memset(save_memory, 0xFF, SAVE_SIZE);
        program = start_game(words[2]);
    }
    if (!program) {
        fprintf(stderr, "usage: lockstep_md COLLECTION.gba GAME FRAMES SEED [--keys \"KEYS...\"] [--places FILE] [--every-line]"
                " [--interpreter]\n");
        return 2;
    }
    long frames = atol(words[3]);
    random_seed = atoi(words[4]);
    for (int i = 5; i < word_count; i++) {
        if (!strcmp(words[i], "--every-line"))
            every_line = 1;
        else if (!strcmp(words[i], "--interpreter"))
            interpret = 1;
        else if (!strcmp(words[i], "--places") && i + 1 < word_count)
            places = words[++i];
        else if (!strcmp(words[i], "--keys") && i + 1 < word_count)
            for (char *word = strtok(words[++i], " "); word && key_count < 256; word = strtok(0, " "))
                keys[key_count++] = word;
    }

    m68k_reset(interpret ? &nothing : program, &machine);
    m68k_init();
    m68k_set_cpu_type(1);
    m68k_pulse_reset();
    m68k_execute(1);                          /* the first call only spends the time of the reset */

    long frame;
    unsigned long instructions = 0;
    for (frame = 0; frame < frames && !bad; frame++) {
        md_begin_frame(megadrive_buttons(next_buttons(keys, key_count), controller), 0);
        while (md.line < MD_LINES && !bad) {
            u32 before = m68k_done;
            count = next = 0;
            md_run_line();
            instructions += m68k_done - before;
            if (run_reference()) {
                compare_registers();
                if (every_line)
                    compare_ram();
            } else {
                /* the interrupt stays for the next line */
                struct Access waiting = accesses[next];
                accesses[0] = waiting;
                fprintf(stderr, "an interrupt at the end of a line\n");
            }
            if (bad)
                printf("frame %ld, line %d\n", frame, md.line - 1);
        }
        if (!bad)
            compare_ram();
        md_end_frame();
    }
    if (places)
        write_places(places);
    printf("%s after %ld frames; %.0f instructions per frame, %.1f of them interpreted\n", bad ? "DIFFERENT" : "equal", frame,
           (double)instructions / frame, (double)m68k_interpreted / frame);
    return bad;
}
