/* vdp.c - memory, registers, DMA and interrupts of the Mega Drive's video chip. */
#include <string.h>
#include "vdp.h"

/* v->target: the low four bits say what is read or written, bit 5 asks for a DMA */
enum {
    READ_VIDEO_RAM = 0, WRITE_VIDEO_RAM = 1, WRITE_COLOURS = 3, READ_SCROLL = 4, WRITE_SCROLL = 5, READ_COLOURS = 8,
    TARGET = 15, DMA = 0x20
};

/* registers */
enum {
    R0_LINE_INTERRUPT = 0x10,
    R1_DMA_ALLOWED = 0x10, R1_FRAME_INTERRUPT = 0x20, R1_PICTURE_ON = 0x40,
    REG_LINES_TO_INTERRUPT = 10, REG_WIDTH = 12, REG_STEP = 15, REG_DMA_LENGTH = 19, REG_DMA_SOURCE = 21
};

void vdp_reset(struct Vdp *v)
{
    memset(v, 0, sizeof *v);
}

int vdp_columns(const struct Vdp *v)
{
    return v->reg[REG_WIDTH] & 1 ? 320 : 256;
}

/* ---- interrupts ---------------------------------------------------------------------------------------------------------- */

void vdp_begin_line(struct Vdp *v, int line)
{
    if (line > MD_VISIBLE_LINES)
        v->lines_to_interrupt = v->reg[REG_LINES_TO_INTERRUPT];
    else if (v->lines_to_interrupt-- == 0) {
        v->lines_to_interrupt = v->reg[REG_LINES_TO_INTERRUPT];
        v->line_interrupt = 1;
    }
    if (line == MD_VISIBLE_LINES)
        v->frame_interrupt = 1;
}

int vdp_interrupt_level(const struct Vdp *v)
{
    if (v->frame_interrupt && (v->reg[1] & R1_FRAME_INTERRUPT))
        return 6;
    return v->line_interrupt && (v->reg[0] & R0_LINE_INTERRUPT) ? 4 : 0;
}

void vdp_interrupt_begins(struct Vdp *v, int level)
{
    if (level == 6)
        v->frame_interrupt = 0;
    else
        v->line_interrupt = 0;
}

/* ---- reading --------------------------------------------------------------------------------------------------------------- */

uint16_t vdp_read_data(struct Vdp *v)
{
    uint32_t at = v->address & 0xFFFE, number = v->address >> 1 & 63;
    uint16_t value = 0;

    v->second_word = 0;
    switch (v->target & TARGET) {
    case READ_VIDEO_RAM:
        value = v->video_ram[at] << 8 | v->video_ram[at + 1];
        break;
    case READ_COLOURS:
        value = v->colours[number];
        break;
    case READ_SCROLL:
        value = number < 40 ? v->vertical_scroll[number] : 0;
        break;
    }
    v->address = (v->address + v->reg[REG_STEP]) & 0xFFFF;
    return value;
}

uint16_t vdp_read_status(struct Vdp *v, int line, int cycle)
{
    enum { ALWAYS = 0x3400, WRITES_DONE = 0x200, FRAME_INTERRUPT = 0x80, BETWEEN_FRAMES = 8, BETWEEN_LINES = 4 };
    uint16_t status = ALWAYS | WRITES_DONE | v->sprite_flags;

    if (v->frame_interrupt)
        status |= FRAME_INTERRUPT;
    if (line >= MD_VISIBLE_LINES || !(v->reg[1] & R1_PICTURE_ON))
        status |= BETWEEN_FRAMES;
    if (cycle >= 400)
        status |= BETWEEN_LINES;
    v->sprite_flags = 0;
    v->second_word = 0;
    return status;
}

/* line in the high byte, column / 2 in the low one; both skip some numbers between two pictures or lines */
uint16_t vdp_read_counter(const struct Vdp *v, int line, int cycle)
{
    int most = v->reg[REG_WIDTH] & 1 ? 0xB6 : 0x93, count = v->reg[REG_WIDTH] & 1 ? 210 : 171;
    int column = cycle * count / MD_LINE_CYCLES;

    if (column > most)
        column += 256 - count;
    return (line > 0xEA ? line - 6 : line) << 8 | (column & 255);
}

/* ---- writing --------------------------------------------------------------------------------------------------------------- */

static void write_word(struct Vdp *v, uint16_t value)
{
    uint32_t at = v->address, number = at >> 1 & 63;

    switch (v->target & TARGET) {
    case WRITE_VIDEO_RAM:                                 /* an odd address turns the two bytes round */
        v->video_ram[at & 0xFFFF] = value >> 8;
        v->video_ram[(at ^ 1) & 0xFFFF] = value;
        break;
    case WRITE_COLOURS:
        v->colours[number] = value & 0xEEE;
        break;
    case WRITE_SCROLL:
        if (number < 40)
            v->vertical_scroll[number] = value & 0x7FF;
        break;
    }
    v->address = (at + v->reg[REG_STEP]) & 0xFFFF;
}

static int dma_length(struct Vdp *v)
{
    int length = v->reg[REG_DMA_LENGTH] | v->reg[REG_DMA_LENGTH + 1] << 8;

    v->reg[REG_DMA_LENGTH] = v->reg[REG_DMA_LENGTH + 1] = 0;
    return length ? length : 0x10000;
}

static void fill(struct Vdp *v, uint16_t value)
{
    int length = dma_length(v);

    write_word(v, value);
    while (length--) {
        v->video_ram[(v->address ^ 1) & 0xFFFF] = value >> 8;
        v->address = (v->address + v->reg[REG_STEP]) & 0xFFFF;
    }
}

static void copy_inside_video_ram(struct Vdp *v)
{
    int length = dma_length(v);
    uint16_t from = v->reg[REG_DMA_SOURCE] | v->reg[REG_DMA_SOURCE + 1] << 8;

    while (length--) {
        v->video_ram[(v->address ^ 1) & 0xFFFF] = v->video_ram[from ^ 1];
        from++;
        v->address = (v->address + v->reg[REG_STEP]) & 0xFFFF;
    }
}

/* Words from the memory of the 68000, which stands still meanwhile. */
static int copy_from_memory(struct Vdp *v, int line)
{
    int length = dma_length(v), words = length;
    uint32_t from = (uint32_t)(v->reg[REG_DMA_SOURCE] | v->reg[REG_DMA_SOURCE + 1] << 8 | (v->reg[REG_DMA_SOURCE + 2] & 0x7F) << 16) << 1;
    int bytes_per_line = line >= MD_VISIBLE_LINES || !(v->reg[1] & R1_PICTURE_ON) ? 205 : 18;

    while (words--) {
        write_word(v, vdp_read_memory(from));
        from = (from & 0xFE0000) | ((from + 2) & 0x1FFFF);
    }
    v->reg[REG_DMA_SOURCE] = from >> 1;
    v->reg[REG_DMA_SOURCE + 1] = from >> 9;
    return (int)((int64_t)length * 2 * MD_LINE_CYCLES / bytes_per_line);
}

static int begin_dma(struct Vdp *v, int line)
{
    switch (v->reg[REG_DMA_SOURCE + 2] >> 6) {
    case 2:
        v->fill_waits = 1;
        return 0;
    case 3:
        copy_inside_video_ram(v);
        return 0;
    default:
        return copy_from_memory(v, line);
    }
}

int vdp_write_data(struct Vdp *v, uint16_t value)
{
    v->second_word = 0;
    if (v->fill_waits) {
        v->fill_waits = 0;
        fill(v, value);
    } else
        write_word(v, value);
    return 0;
}

int vdp_write_command(struct Vdp *v, uint16_t value, int line)
{
    if (v->second_word) {
        v->second_word = 0;
        v->address = (v->address & 0x3FFF) | (value & 3) << 14;
        v->target = (v->target & 3) | (value >> 2 & 0x3C);
        return (v->target & DMA) && (v->reg[1] & R1_DMA_ALLOWED) ? begin_dma(v, line) : 0;
    }
    if ((value & 0xC000) == 0x8000) {                     /* a register: 100rrrrr vvvvvvvv */
        v->reg[value >> 8 & 31] = value;
        v->target = 0;
        return 0;
    }
    v->second_word = 1;
    v->address = (v->address & 0xC000) | (value & 0x3FFF);
    v->target = (v->target & 0x3C) | value >> 14;
    return 0;
}
