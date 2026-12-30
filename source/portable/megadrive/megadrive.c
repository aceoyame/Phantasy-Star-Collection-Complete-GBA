/* megadrive.c - bus, controller and time of the Mega Drive. */
#include <string.h>
#include "../z80/z80_machine.h"
#include "megadrive.h"

struct MegaDrive md;

/* ---- time ------------------------------------------------------------------------------------------------------------------------- */

/* Cycles of the 68000 since the line began.  It counts a few instructions in advance, see TIME in m68k.h. */
static int cycle_in_line(void)
{
    int cycle = md.line_cycles - m68k_left;

    return cycle < 0 ? 0 : cycle > md.line_cycles ? md.line_cycles : cycle;
}

static uint64_t now(void)
{
    return md.line_begins + cycle_in_line();
}

/* The Z80 runs up to a time; its clock is 7/15 of that of the 68000. */
static void run_z80_until(uint64_t time)
{
    uint32_t t_states;

    if (time <= md.z80_time)
        return;
    md.z80_rest += (uint32_t)(time - md.z80_time) * 7;
    t_states = md.z80_rest / 15;
    md.z80_rest %= 15;
    md.z80_time = time;
    if (!md.z80_stands_still && !md.z80_in_reset)
        z80_run(t_states);
}

/* Time for what the Z80 does at this moment. */
static uint64_t z80_now(void)
{
    int64_t behind = (int64_t)z80_left * 15 / 7;

    return behind > 0 && (uint64_t)behind < md.z80_time ? md.z80_time - behind : md.z80_time;
}

/* ---- the memory of the Z80: 0000 RAM, 4000 FM chip, 6000 bank, 7F11 PSG, 8000 a piece of the 68000's memory ------------------------ */

/* These do not go through RB and WB: they are not accesses of the 68000, whose accesses a test may write down. */
static u8 z80_reads_bank(u32 address)
{
    return address < m68k_rom_size || is_ram(address) ? RB(address) : md_read(address, 1);
}

static void z80_writes_bank(u32 address, u8 value)
{
    if (is_ram(address))
        WB(address, value);
    else
        md_write(address, 1, value);
}

static u8 z80_reads(u16 address)
{
    if (address < 0x6000)
        return md_sound_read_fm(&md.sound, z80_now());
    if (address < 0x8000)
        return 0xFF;
    return z80_reads_bank(md.z80_bank | (address & 0x7FFF));
}

static void z80_writes(u16 address, u8 value)
{
    if (address < 0x6000)
        md_sound_write_fm(&md.sound, address & 3, value, z80_now());
    else if (address < 0x6100)                            /* the number of the bank comes bit by bit */
        md.z80_bank = (md.z80_bank >> 1 | (u32)(value & 1) << 23) & 0xFF8000;
    else if (address >= 0x7F10 && address < 0x7F18)
        md_sound_write_psg(&md.sound, value, z80_now());
    else if (address >= 0x8000)
        z80_writes_bank(md.z80_bank | (address & 0x7FFF), value);
}

static u8 no_port(u8 port)
{
    (void)port;
    return 0xFF;
}

static void no_output(u8 port, u8 value)
{
    (void)port, (void)value;
}

static int z80_interrupt_wanted(void)
{
    return md.z80_interrupt;
}

static u32 one_bank(u32 slot)
{
    (void)slot;
    return 0;
}

static const struct Z80Program *driver_program;

static void reset_z80(void)
{
    static const struct Z80Machine machine = { z80_reads, z80_writes, no_port, no_output, z80_interrupt_wanted, one_bank };

    z80_reset(driver_program, &machine);
    memset(z80_page, 0, sizeof z80_page);
    memset(z80_page_to_write, 0, sizeof z80_page_to_write);
    z80_page[0] = z80_page[1] = z80_page_to_write[0] = z80_page_to_write[1] = md.z80_ram;
}

static void write_z80_bus(u32 value)                      /* A11100: 1 = the 68000 wants the bus */
{
    run_z80_until(now());
    md.z80_stands_still = value & 1;
}

static void write_z80_reset(u32 value)                    /* A11200: 0 = reset */
{
    run_z80_until(now());
    if (!(value & 1) && !md.z80_in_reset)
        reset_z80();
    md.z80_in_reset = !(value & 1);
}

/* ---- controller --------------------------------------------------------------------------------------------------------------------- */

static u32 read_controller(void)
{
    u32 pressed = md.buttons;

    if (md.shows_second_half)                             /* 1CBRLDU */
        return 0xFF & ~(pressed & 0x3F);
    return 0xB3 & ~((pressed & 3) | (pressed & (MD_A | MD_START)) >> 2);               /* 0SA00DU */
}

static u32 read_port(u32 address)
{
    enum { NOT_JAPANESE_60_HERTZ = 0xA0 };

    switch (address & 0x1F) {
    case 1:
        return NOT_JAPANESE_60_HERTZ;
    case 3:
        return read_controller();
    case 5: case 7:
        return 0x7F;
    case 9: case 11: case 13:
        return md.port_control[(address & 0x1F) / 2 - 4];
    default:
        return 0;
    }
}

static void write_port(u32 address, u32 value)
{
    if ((address & 0x1F) == 3)
        md.shows_second_half = value >> 6 & 1;
    else if ((address & 0x1F) >= 9 && (address & 0x1F) <= 13)
        md.port_control[(address & 0x1F) / 2 - 4] = value;
}

/* ---- the cartridge: what a game keeps when the power is off -------------------------------------------------------------------- */

enum { BATTERY_START = 0x200000, BATTERY_END = 0x204000 };

static u32 rom_size;

/* A cartridge of more than 2 MB has something else at 200000.  Its program switches between the two with A130F1. */
static void show_battery(int on)
{
    md.shows_battery = on;
    m68k_rom_size = on && rom_size > BATTERY_START ? BATTERY_START : rom_size;
}

void md_use_battery(void)
{
    md.has_battery = 1;
    show_battery(rom_size <= BATTERY_START);
}

int md_battery_is_ready(void)
{
    return md.battery_changed && !--md.battery_changed;
}

static u32 read_saves(u32 address)
{
    if (!(address & 1))
        return md.has_battery ? 0xFF : 0;
    return md.has_battery ? md.battery[(address & 0x3FFF) >> 1] : eeprom_read(&md.eeprom);
}

static void write_saves(u32 address, u32 value)
{
    if (md.has_battery && (address & 1)) {
        md.battery[(address & 0x3FFF) >> 1] = value;
        md.battery_changed = 2;
    } else if (address == 0x200001)
        eeprom_write(&md.eeprom, value);
}

/* ---- the bus of the 68000 -------------------------------------------------------------------------------------------------------------- */

static int is_saves(u32 address)
{
    return address >= BATTERY_START && address < BATTERY_END;
}

static int is_vdp(u32 address)
{
    return (address & 0xE00000) == 0xC00000;
}

static u32 read_vdp(u32 address)
{
    switch (address & 0x1C) {
    case 0:
        return vdp_read_data(&md.vdp);
    case 4:
        return vdp_read_status(&md.vdp, md.line, cycle_in_line());
    case 8: case 12:
        return vdp_read_counter(&md.vdp, md.line, cycle_in_line());
    default:
        return 0xFFFF;
    }
}

static void write_vdp(u32 address, u32 value)
{
    switch (address & 0x1C) {
    case 0:
        m68k_left -= vdp_write_data(&md.vdp, value);
        break;
    case 4:
        m68k_left -= vdp_write_command(&md.vdp, value, md.line);
        break;
    case 0x10: case 0x14:
        run_z80_until(now());
        md_sound_write_psg(&md.sound, value, now());
        break;
    }
}

uint16_t vdp_read_memory(uint32_t address)
{
    return RW(address);
}

static u32 read_byte(u32 address)
{
    if (address >= 0xA00000 && address < 0xA10000) {
        run_z80_until(now());
        if ((address & 0x7FFF) < 0x4000)
            return md.z80_ram[address & 0x1FFF];
        return (address & 0x7FFF) < 0x6000 ? md_sound_read_fm(&md.sound, now()) : 0xFF;
    }
    if (address >= 0xA10000 && address < 0xA10020)
        return read_port(address);
    if (is_saves(address))
        return read_saves(address);
    if (address < rom_size)                               /* hidden from RB and RW while the battery is there */
        return M68K_BYTE(m68k_rom, address);
    if ((address & 0xFFFFFE) == 0xA11100)
        return address & 1 ? 0 : !md.z80_stands_still;    /* 0: the 68000 has the bus */
    if (is_vdp(address))
        return read_vdp(address) >> (address & 1 ? 0 : 8) & 255;
    if (address >= MD_EXTRA_RAM && address < MD_EXTRA_RAM + sizeof md.extra_ram)
        return md.extra_ram[address - MD_EXTRA_RAM];
    return 0xFF;
}

static void write_byte(u32 address, u32 value)
{
    if (address >= 0xA00000 && address < 0xA10000) {
        run_z80_until(now());
        if ((address & 0x7FFF) < 0x4000)
            md.z80_ram[address & 0x1FFF] = value;
        else if ((address & 0x7FFF) < 0x6000)
            md_sound_write_fm(&md.sound, address & 3, value, now());
        else
            z80_writes(address & 0x7FFF, value);
    } else if (address >= 0xA10000 && address < 0xA10020)
        write_port(address, value);
    else if (is_saves(address))
        write_saves(address, value);
    else if (address == 0xA130F1 && md.has_battery)
        show_battery(value & 1);
    else if (address == 0xA11100)
        write_z80_bus(value);
    else if (address == 0xA11200)
        write_z80_reset(value);
    else if (is_vdp(address))                             /* a byte is written twice, into both halves of the word */
        write_vdp(address, value | value << 8);
}

u32 md_read(u32 address, int size)
{
    if (size == 1)
        return read_byte(address);
    if (size == 4) {
        u32 high = md_read(address, 2);
        return high << 16 | md_read(address + 2, 2);
    }
    return is_vdp(address) ? read_vdp(address) : read_byte(address) << 8 | read_byte(address + 1);
}

void md_write(u32 address, int size, u32 value)
{
    if (size == 1)
        write_byte(address, value);
    else if (size == 4) {
        md_write(address, 2, value >> 16);
        md_write(address + 2, 2, value & 0xFFFF);
    } else if (is_vdp(address))
        write_vdp(address, value);
    else {
        write_byte(address, value >> 8);
        if (address != 0xA11100 && address != 0xA11200)
            write_byte(address + 1, value & 255);
    }
}

int md_interrupt_level(void)
{
    return vdp_interrupt_level(&md.vdp);
}

void md_interrupt_begins(int level)
{
    vdp_interrupt_begins(&md.vdp, level);
}

/* ---- hooks -------------------------------------------------------------------------------------------------------------------------------- */

static struct M68kMachine machine_of_68000 = { md_read, md_write, md_interrupt_level, md_interrupt_begins, 0 };

void md_set_hook(int (*hook)(u32 address))
{
    machine_of_68000.hook = hook;
}

int md_wait_here(u32 address)
{
    m68k.pc = address;
    m68k_left = 0;
    return 1;
}

/* ---- running ------------------------------------------------------------------------------------------------------------------------------ */

void md_reset(const u16 *rom, u32 size, const struct M68kProgram *program, const struct Z80Program *driver)
{
    memset(&md, 0, sizeof md);
    md_set_hook(0);
    memset(m68k_ram, 0, sizeof m68k_ram);
    m68k_rom = rom;
    m68k_rom_size = rom_size = size;
    memset(md.eeprom.data, 0xFF, sizeof md.eeprom.data);
    eeprom_reset(&md.eeprom);
    vdp_reset(&md.vdp);
    md_sound_reset(&md.sound, 44100);
    driver_program = driver;
    reset_z80();
    md.z80_in_reset = 1;
    md.shows_second_half = 1;
    m68k_reset(program, &machine_of_68000);
}

int md_draws = 1;

static void draw_line(int line, uint32_t *picture)
{
    uint32_t *out = picture + line * MD_MOST_COLUMNS;
    int border = (MD_MOST_COLUMNS - vdp_columns(&md.vdp)) / 2;

    if (line >= MD_VISIBLE_LINES)
        return;
    if (!md_draws) {
        vdp_skip_line(&md.vdp, line);
        return;
    }
    memset(out, 0, MD_MOST_COLUMNS * sizeof *out);
    vdp_draw_line(&md.vdp, line, out + border);
}

void md_begin_frame(uint8_t buttons, int16_t *sound)
{
    md.buttons = buttons;
    md.line = 0;
    md_sound_begin_frame(&md.sound, sound);
}

/* A line takes 3420 cycles of the console's clock; the 68000 has a seventh of it. */
static void begin_line(void)
{
    enum { CLOCKS_PER_LINE = 3420, CLOCKS_PER_CYCLE = 7 };

    md.clock_rest += CLOCKS_PER_LINE;
    md.line_cycles = md.clock_rest / CLOCKS_PER_CYCLE;
    md.clock_rest %= CLOCKS_PER_CYCLE;
    md.z80_interrupt = md.line == MD_VISIBLE_LINES;
}

static void end_line(void)
{
    md.line_begins += md.line_cycles;
    run_z80_until(md.line_begins);
    md.line++;
}

void md_run_line(void)
{
    begin_line();
    vdp_begin_line(&md.vdp, md.line);
    m68k_run(md.line_cycles);
    end_line();
}

int md_end_frame(void)
{
    md.frame++;
    return md_sound_end_frame(&md.sound, md.line_begins);
}

int md_run_frame(uint8_t buttons, uint32_t *picture, int16_t *sound)
{
    md_begin_frame(buttons, sound);
    while (md.line < MD_LINES) {
        draw_line(md.line, picture);
        md_run_line();
    }
    return md_end_frame();
}

int md_stand_still(uint32_t *picture, int16_t *sound)
{
    md_begin_frame(0, sound);
    while (md.line < MD_LINES) {
        draw_line(md.line, picture);
        begin_line();
        end_line();
    }
    return md_end_frame();
}

void md_visit_state(void (*visit)(void *memory, size_t size))
{
    /* Keep the legacy byte layout but never serialize or import a host audio
     * buffer address. The pointer is rebound by the next frame. */
    size_t at = offsetof(struct MegaDrive, sound.loudspeaker.out);
    uint8_t unused[sizeof md.sound.loudspeaker.out] = {0};
    visit(&md, at);
    visit(unused, sizeof unused);
    visit((uint8_t *)&md + at + sizeof unused, sizeof md - at - sizeof unused);
    visit(&m68k, sizeof m68k);
    visit(&m68k_left, sizeof m68k_left);
    visit(m68k_ram, sizeof m68k_ram);
    visit(&z80, sizeof z80);
    visit(&z80_left, sizeof z80_left);
}

void md_state_restored(void)
{
    md.sound.loudspeaker.out = NULL;
    show_battery(md.shows_battery);
}
