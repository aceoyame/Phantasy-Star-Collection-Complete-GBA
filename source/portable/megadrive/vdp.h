/* vdp.h - the video chip of the Mega Drive: memory, registers, DMA, interrupts.  The picture is in picture.c. */
#ifndef VDP_H
#define VDP_H
#include <stdint.h>

enum {
    MD_LINES = 262,                           /* per frame */
    MD_VISIBLE_LINES = 224,
    MD_LINE_CYCLES = 488,                     /* of the 68000 */
    MD_MOST_COLUMNS = 320                     /* or 256 */
};

struct Vdp {
    uint8_t video_ram[0x10000];               /* as the 68000 sees it: high byte first */
    uint16_t colours[64];                     /* 0000BBB0GGG0RRR0 */
    uint16_t vertical_scroll[40];
    uint8_t reg[32];

    uint32_t address;                         /* of the next access */
    uint8_t target;                           /* what the access is for, see vdp.c */
    uint8_t second_word;                      /* a command has two words: is the second one due? */
    uint8_t fill_waits;                       /* a DMA that fills: it begins with the next word of data */

    uint8_t frame_interrupt, line_interrupt;  /* wanted; whether they are allowed is in reg[1] and reg[0] */
    uint8_t sprite_flags;                     /* bits 5 and 6 of the status */
    int lines_to_interrupt;
};

void vdp_reset(struct Vdp *v);
void vdp_begin_line(struct Vdp *v, int line);
int vdp_interrupt_level(const struct Vdp *v);             /* 6, 4 or 0 */
void vdp_interrupt_begins(struct Vdp *v, int level);

/* line, cycle: where the picture is now */
uint16_t vdp_read_data(struct Vdp *v);
uint16_t vdp_read_status(struct Vdp *v, int line, int cycle);
uint16_t vdp_read_counter(const struct Vdp *v, int line, int cycle);

/* Both return how many cycles the 68000 has to wait, which is only much for a DMA. */
int vdp_write_data(struct Vdp *v, uint16_t value);
int vdp_write_command(struct Vdp *v, uint16_t value, int line);

/* supplied by the machine: DMA reads the memory of the 68000 */
uint16_t vdp_read_memory(uint32_t address);

int vdp_columns(const struct Vdp *v);         /* 320 or 256 */
void vdp_draw_line(struct Vdp *v, int line, uint32_t *out);           /* line 0 to 223, colours as BBGGRR */

/* The same without a picture: only what the program can notice of it. */
void vdp_skip_line(struct Vdp *v, int line);

/* Draws a tile over a finished picture, for windows that are not the game's own.  entry: as in the maps of the planes; pitch: from one
 * row of the picture to the next. */
void vdp_draw_tile(const struct Vdp *v, unsigned entry, uint32_t *out, int pitch);
#endif
