/* mastersystem.c - memory map, video chip and ports of the Master System and the Game Gear.  The picture is in picture.c. */
#include <string.h>
#include "mastersystem.h"

enum { FRAME_DONE = 0x80 };                   /* in m->status */

/* video registers */
enum {
    R0_LINE_INTERRUPT = 0x10,
    R1_FRAME_INTERRUPT = 0x20
};

void sms_reset(struct MasterSystem *m, const uint8_t *rom, unsigned rom_size)
{
    memset(m, 0, sizeof *m);
    m->bank[2] = 1;
    m->bank[3] = 2;
    m->rom = rom;
    m->rom_size = rom_size;
    m->lines_to_interrupt = 255;
    m->buttons = 0xFF;
}

void sms_begin_line(struct MasterSystem *m)
{
    if (m->line > SMS_HEIGHT)
        m->lines_to_interrupt = m->video_register[10];
    else if (m->lines_to_interrupt-- == 0) {
        m->lines_to_interrupt = m->video_register[10];
        m->line_interrupt = 1;
    }
    if (m->line == SMS_HEIGHT)
        m->status |= FRAME_DONE;
}

int sms_interrupt(const struct MasterSystem *m)
{
    return ((m->status & FRAME_DONE) && (m->video_register[1] & R1_FRAME_INTERRUPT)) ||
           (m->line_interrupt && (m->video_register[0] & R0_LINE_INTERRUPT));
}

/* ---- ports -------------------------------------------------------------------------------------------------------------
 *
 *     00-06  Game Gear only: START, serial cable, stereo
 *     40-7F  line counter, writing: sound chip SN76489
 *     80-BF  video chip: even data, odd commands and status
 *     C0-FF  buttons
 *     F0-F2  Master System with FM unit: YM2413 register, its value, and which of the two chips is heard */

enum { FM_REGISTER = 0xF0, FM_CHOICE = 0xF2 };

static int is_fm_port(const struct MasterSystem *m, uint8_t port)
{
    return m->has_fm && port >= FM_REGISTER && port <= FM_CHOICE;
}

int sms_is_sound_port(const struct MasterSystem *m, uint8_t port)
{
    return (port >= 0x40 && port < 0x80) || (port == 6 && m->is_gamegear) || is_fm_port(m, port);
}

static uint8_t read_video_data(struct MasterSystem *m)
{
    uint8_t value = m->read_buffer;

    m->read_buffer = m->video_ram[m->video_address & 0x3FFF];
    m->video_address++;
    m->second_byte = 0;
    return value;
}

static uint8_t read_video_status(struct MasterSystem *m)
{
    uint8_t status = m->status;

    m->status &= 0x1F;
    m->second_byte = 0;
    m->line_interrupt = 0;
    return status;
}

/* The line counter has 256 values for 262 lines, so it goes back once. */
static uint8_t line_counter(const struct MasterSystem *m)
{
    return m->line > 0xDA ? m->line - 6 : m->line;
}

uint8_t sms_in(struct MasterSystem *m, uint8_t port)
{
    if (port < 7 && m->is_gamegear) {
        if (port == 0)
            return (m->start ? 0 : 0x80) | 0x40;
        return port == 5 ? 0 : 0xFF;
    }
    if (port < 0x40)
        return 0xFF;
    if (port < 0x80)
        return port & 1 ? 0 : line_counter(m);
    if (port < 0xC0)
        return port & 1 ? read_video_status(m) : read_video_data(m);
    if (port == FM_CHOICE && !m->is_gamegear)
        return m->has_fm ? m->sound_choice : 2;           /* a game finds the FM unit by writing here and reading it back */
    return port & 1 ? 0xFF : m->buttons;
}

static void write_video_data(struct MasterSystem *m, uint8_t value)
{
    m->second_byte = 0;
    if (m->video_command != 3)
        m->video_ram[m->video_address & 0x3FFF] = value;
    else if (!m->is_gamegear)
        m->colours[m->video_address & 31] = value;        /* one byte, 00BBGGRR */
    else if (m->video_address & 1) {                      /* two bytes, 0000BBBBGGGGRRRR */
        m->colours[(m->video_address & 63) - 1] = m->colour_latch;
        m->colours[m->video_address & 63] = value & 15;
    } else
        m->colour_latch = value;
    m->read_buffer = value;
    m->video_address++;
}

static void write_video_command(struct MasterSystem *m, uint8_t value)
{
    if (!m->second_byte) {
        m->command_low = value;
        m->second_byte = 1;
        m->video_address = (m->video_address & 0x3F00) | value;
        return;
    }
    m->second_byte = 0;
    m->video_command = value >> 6;
    m->video_address = (value & 0x3F) << 8 | m->command_low;
    if (m->video_command == 0) {
        m->read_buffer = m->video_ram[m->video_address & 0x3FFF];
        m->video_address++;
    } else if (m->video_command == 2)
        m->video_register[value & 15] = m->command_low;
}

void sms_out(struct MasterSystem *m, uint8_t port, uint8_t value)
{
    if (sms_is_sound_port(m, port)) {
        m->sound_checksum = (m->sound_checksum ^ value ^ (uint32_t)m->line << 8 ^ (uint32_t)port << 20) * 16777619u;
        m->sound_commands++;
        if (port == FM_CHOICE)
            m->sound_choice = value & 3;
    } else if (port >= 0x80 && port < 0xC0) {
        if (port & 1)
            write_video_command(m, value);
        else
            write_video_data(m, value);
    }
}

/* ---- memory: three slots of 16 KB for the cartridge, then 8 KB of RAM twice ---------------------------------------- */

enum { CARTRIDGE_RAM_ON = 8, SECOND_RAM_BANK = 4 };       /* bits of bank[0] */

static unsigned ram_offset(const struct MasterSystem *m, unsigned address)
{
    return (address & 0x3FFF) + (m->bank[0] & SECOND_RAM_BANK ? 0x4000 : 0);
}

const uint8_t *sms_page(const struct MasterSystem *m, int page)
{
    if (page >= 6)
        return m->ram;
    if (page >= 4 && (m->bank[0] & CARTRIDGE_RAM_ON)) {
        static const uint8_t nothing[0x2000] = { [0 ... 0x1FFF] = 0xFF };
        unsigned offset = ram_offset(m, page * 0x2000);
        return offset < m->cartridge_ram_size ? m->cartridge_ram + offset : nothing;
    }
    return m->rom + ((unsigned)m->bank[1 + page / 2] * 0x4000 + page % 2 * 0x2000) % m->rom_size;
}

int sms_write(struct MasterSystem *m, unsigned address, uint8_t value)
{
    if (address >= 0xC000) {
        m->ram[address & 0x1FFF] = value;
        if (address >= 0xFFFC) {
            int changed = m->bank[address & 3] != value;
            m->bank[address & 3] = value;
            return changed;
        }
    } else if (address >= 0x8000 && (m->bank[0] & CARTRIDGE_RAM_ON) && ram_offset(m, address) < m->cartridge_ram_size)
        m->cartridge_ram[ram_offset(m, address)] = value;
    return 0;
}
