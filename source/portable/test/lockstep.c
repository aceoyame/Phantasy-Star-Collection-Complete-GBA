/* lockstep.c - the original program in a reference processor and the translated one, side by side, with the same random buttons.
 *
 *     lockstep COLLECTION.gba GAME FRAMES SEED [--save FILE] [--keys KEYS...]... [--places FILE] [--finished] [--interpreter]
 *
 * After every one of the 262 lines of a frame all registers have to be equal, after every frame the whole machine: work RAM,
 * video RAM, colours, save memory, and number, order and time of the sound commands.
 *
 * One thing may differ: the flags.  The translation leaves out those that nobody reads.  They can still be seen in the flag
 * register and in the bytes that PUSH AF leaves in the work RAM, so these are not compared.  If one of them did matter, a jump
 * or a result would soon be different.
 *
 *     GAME              psi, adventure or gaiden
 *     --save FILE       a save file of the collection
 *     --keys "WORDS"    presses these buttons first, for example to load a save (words as in keys.h)
 *     --places FILE     adds every place that the program jumped to; translate.py wants to know them
 *     --finished        the save memory says that the game was finished once: opens New Game Plus and the debug menu
 *     --interpreter     checks the interpreter alone, instruction by instruction */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../collection/collection.h"
#include "../collection/eightbit.h"
#include "../collection/gba_memory.h"
#include "../z80/z80_machine.h"
#include "keys.h"
#include "reference.h"

static struct EightBitMachine original;       /* the other one is "eightbit" in collection/eightbit.c */
static uint8_t original_saves[SAVE_SIZE];     /* its save memory; the other one is save_memory */
static uint8_t holds_flags[0x2000];           /* bytes of the work RAM that PUSH AF has written */

/* ---- the reference and its machine ---- */

static uint8_t original_read(uint16_t address)
{
    return machine_page(&original, address >> 13)[address & 0x1FFF];
}

static void original_write(uint16_t address, uint8_t value)
{
    if (address >= 0xC000)
        holds_flags[address & 0x1FFF] = 0;
    if (original.number == GAIDEN && address == 0xFFFF && (value == 0x6B || value == 0x6C)) {
        struct Registers r = reference_registers();
        machine_gaiden_transfer(&original, value, r.de, r.hl);
    }
    machine_write(&original, address, value);
}

static uint8_t original_in(uint8_t port)
{
    return sms_in(&original.console, port);
}

static void original_out(uint8_t port, uint8_t value)
{
    sms_out(&original.console, port, value);
}

static uint8_t place_seen[3][256][0x4000];    /* slot, bank, address in the slot */

/* Runs a step and notes where the program jumped to, except when it goes on after an interrupt. */
static int step_original(void)
{
    static uint16_t interrupted_at, interrupted_sp;
    static int in_interrupt;
    struct Registers before = reference_registers();
    int is_push_af = original_read(before.pc) == 0xF5;
    int t_states = reference_step(sms_interrupt(&original.console));
    struct Registers after = reference_registers();

    if (is_push_af)
        holds_flags[(before.sp - 2) & 0x1FFF] = 1;

    if (after.pc == 0x38 && before.iff1 && !after.iff1) {
        interrupted_sp = after.sp;
        interrupted_at = original_read(after.sp) | original_read(after.sp + 1) << 8;
        in_interrupt = 1;
    } else if (in_interrupt && before.sp == interrupted_sp && after.pc == interrupted_at)
        in_interrupt = 0;
    else if ((uint16_t)(after.pc - before.pc - 1) > 3 && after.pc < 0xC000) {
        int slot = after.pc >> 14;
        place_seen[slot][slot ? original.console.bank[slot + 1] : 0][after.pc & 0x3FFF] = 1;
    }
    return t_states;
}

static void write_places(const char *path)
{
    FILE *file = fopen(path, "a");

    for (int slot = 0; slot < 3; slot++)
        for (int bank = 0; bank < 256; bank++)
            for (int i = 0; i < 0x4000; i++)
                if (place_seen[slot][bank][i])
                    fprintf(file, "%02x %04x\n", bank, slot * 0x4000 + i);
    fclose(file);
}

/* ---- the translation ---- */

static struct Registers translated_registers(void)
{
    struct Registers r = {
        .pc = z80.pc, .sp = z80.sp, .af = z80.a << 8 | z80.f, .bc = z80.bc.both, .de = z80.de.both, .hl = z80.hl.both,
        .ix = z80.ix.both, .iy = z80.iy.both, .af2 = z80.af2, .bc2 = z80.bc2, .de2 = z80.de2, .hl2 = z80.hl2,
        .interrupt_page = z80.interrupt_page, .refresh = z80.refresh, .iff1 = z80.iff1, .iff2 = z80.iff2,
        .halted = z80.halted, .interrupt_mode = z80.interrupt_mode,
    };

    return r;
}

/* ---- comparing ---- */

static void print_registers(const char *name, const struct Registers *r)
{
    printf("  %-11s pc %04X sp %04X af %04X bc %04X de %04X hl %04X ix %04X iy %04X r %02X iff %d%d halted %d, second set"
           " %04X %04X %04X %04X\n", name, r->pc, r->sp, r->af, r->bc, r->de, r->hl, r->ix, r->iy, r->refresh, r->iff1, r->iff2,
           r->halted, r->af2, r->bc2, r->de2, r->hl2);
}

static int registers_differ(long frame, int line, int with_flags)
{
    struct Registers a = reference_registers(), b = translated_registers(), c = a, d = b;

    if (!with_flags) {
        c.af &= 0xFF00, d.af &= 0xFF00;
        c.af2 &= 0xFF00, d.af2 &= 0xFF00;
    }
    if (!memcmp(&c, &d, sizeof c))
        return 0;
    printf("frame %ld, line %d: registers differ\n", frame, line);
    print_registers("original", &a);
    print_registers("translated", &b);
    return 1;
}

/* The first byte that differs, -1 if there is none. */
static int first_difference(const void *a, const void *b, int size, const uint8_t *does_not_count)
{
    for (int i = 0; i < size; i++)
        if (((const uint8_t *)a)[i] != ((const uint8_t *)b)[i] && !(does_not_count && does_not_count[i]))
            return i;
    return -1;
}

static int machines_differ(long frame)
{
    enum { AFTER_RAM = offsetof(struct MasterSystem, video_ram), ADDRESSES = offsetof(struct MasterSystem, rom) };
    const struct {
        const char *name;
        const void *original, *translated;
        int size;
        const uint8_t *does_not_count;
    } pieces[] = {
        { "work RAM", original.console.ram, eightbit.console.ram, sizeof original.console.ram, holds_flags },
        { "console, from video_ram on", original.console.video_ram, eightbit.console.video_ram, ADDRESSES - AFTER_RAM, 0 },
        { "page of the menu", original.page, eightbit.page, sizeof original.page, 0 },
        { "save memory", original_saves, save_memory, SAVE_SIZE, 0 },
    };

    for (unsigned i = 0; i < sizeof pieces / sizeof *pieces; i++) {
        int at = first_difference(pieces[i].original, pieces[i].translated, pieces[i].size, pieces[i].does_not_count);
        if (at >= 0) {
            printf("frame %ld: %s, byte %X: %02X in the original, %02X in the translation\n", frame, pieces[i].name, at,
                   ((const uint8_t *)pieces[i].original)[at], ((const uint8_t *)pieces[i].translated)[at]);
            return 1;
        }
    }
    return 0;
}

static int compare_line(long frame, int line)
{
    int t_states = SMS_CYCLES;
    static int too_much;

    sms_begin_line(&original.console);
    for (t_states -= too_much; t_states > 0;)
        t_states -= step_original();
    too_much = -t_states;
    sms_begin_line(&eightbit.console);
    z80_run(SMS_CYCLES);
    if (z80_left != -too_much)
        printf("frame %ld, line %d: %d T states too many instead of %d\n", frame, line, -(int)z80_left, too_much);
    return registers_differ(frame, line, 0) || z80_left != -too_much;
}

static int compare_instructions(long frame, int line)
{
    sms_begin_line(&original.console);
    sms_begin_line(&eightbit.console);
    for (z80_left += SMS_CYCLES; z80_left > 0;) {
        int before = z80_left, t_states = step_original();
        z80_interpret();
        if (before - z80_left != t_states) {
            printf("the time differs: %d and %d\n", t_states, before - z80_left);
            return 1;
        }
        if (registers_differ(frame, line, 1))
            return 1;
    }
    return 0;
}

/* ---- buttons ---- */

static unsigned random_number(unsigned limit)
{
    static unsigned long long state;
    extern unsigned long long random_seed;

    if (!state)
        state = random_seed;
    state = state * 6364136223846793005ull + 1442695040888963407ull;
    return (state >> 33) % limit;
}

unsigned long long random_seed = 1;

/* half of the time walking, else a button, sometimes START */
static unsigned random_buttons(void)
{
    static const unsigned directions[4] = { K_UP, K_DOWN, K_LEFT, K_RIGHT };
    static int frames_left;
    static unsigned buttons;

    if (frames_left-- > 0)
        return buttons;
    unsigned what = random_number(10);
    frames_left = what < 5 ? 8 + random_number(40) : 3;
    if (what < 5)
        buttons = directions[random_number(4)];
    else if (what < 9)
        buttons = what < 8 ? K_B : K_A;
    else
        buttons = random_number(6) == 0 ? K_START : 0;
    return buttons;
}

/* The buttons of the next frame: first those of --keys, then random ones. */
static unsigned next_buttons(char **words, int count, long frame)
{
    static int word = -1, left;
    static struct Keys keys;

    while (left == 0 && ++word < count) {
        keys = read_keys(words[word]);
        left = keys.hold + keys.wait;
    }
    if (word < count) {
        int pressed = left > keys.wait;
        left--;
        return pressed ? keys.buttons : 0;
    }
    return count == 0 && frame < 400 ? 0 : random_buttons();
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

static int game_number(const char *name)
{
    static const char *const names[EIGHTBIT_GAMES] = { "psi", "adventure", "gaiden" };

    for (int i = 0; i < EIGHTBIT_GAMES; i++)
        if (!strcmp(names[i], name))
            return i;
    fprintf(stderr, "there is no game \"%s\"\n", name);
    exit(2);
}

int main(int count, char **words)
{
    static const struct ReferenceBus bus = { original_read, original_write, original_in, original_out };
    char *keys[256];
    const char *places = 0;
    int instructions = 0, key_count = 0;

    if (count < 5) {
        fprintf(stderr, "usage: lockstep COLLECTION.gba GAME FRAMES SEED [--save FILE] [--keys \"KEYS...\"] [--places FILE] [--finished]"
                " [--interpreter]\n");
        return 2;
    }
    collection_use_rom(read_file(words[1], COLLECTION_SIZE));
    int number = game_number(words[2]);
    long frames = atol(words[3]);
    random_seed = atoi(words[4]);
    memset(save_memory, 0xFF, SAVE_SIZE);
    for (int i = 5; i < count; i++) {
        if (!strcmp(words[i], "--finished")) {
            static const uint8_t note[6] = { 'C', 'L', 'R', 1, 31, 31 ^ 0xA5 };       /* see ingame/clear.h */
            memcpy(save_memory + 0x3FA0, note, sizeof note);
        } else if (!strcmp(words[i], "--interpreter"))
            instructions = 1;
        else if (!strcmp(words[i], "--save") && i + 1 < count)
            memcpy(save_memory, read_file(words[++i], SAVE_SIZE), SAVE_SIZE);
        else if (!strcmp(words[i], "--places") && i + 1 < count)
            places = words[++i];
        else if (!strcmp(words[i], "--keys") && i + 1 < count)
            for (char *word = strtok(words[++i], " "); word && key_count < 256; word = strtok(0, " "))
                keys[key_count++] = word;
    }

    memcpy(original_saves, save_memory, SAVE_SIZE);
    eightbit_start(number);
    machine_reset(&original, number, original_saves);
    reference_reset(&bus);

    long frame, bad = 0;
    for (frame = 0; frame < frames && !bad; frame++) {
        unsigned buttons = next_buttons(keys, key_count, frame);
        machine_set_buttons(&original, buttons);
        machine_set_buttons(&eightbit, buttons);
        for (int line = 0; line < SMS_LINES && !bad; line++) {
            original.console.line = eightbit.console.line = line;
            bad = instructions ? compare_instructions(frame, line) : compare_line(frame, line);
        }
        bad = bad || machines_differ(frame);
        original.console.frame++;
        eightbit.console.frame++;
    }
    if (places)
        write_places(places);
    printf("%s after %ld frames; %.1f instructions per frame interpreted; %d sound commands\n", bad ? "DIFFERENT" : "equal", frame,
           (double)z80_interpreted / frame, original.console.sound_commands);
    return bad;
}
