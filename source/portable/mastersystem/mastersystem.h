/* mastersystem.h - Master System and Game Gear around their processor: memory map, video chip, ports.  No global variables.
 *
 * The Game Gear is a Master System with a smaller picture, more colours, a START button and stereo sound.
 *
 * One frame:  for (m.line = 0; m.line < SMS_LINES; m.line++) { sms_begin_line(&m);  ...run the processor for SMS_CYCLES... } */
#ifndef MASTERSYSTEM_H
#define MASTERSYSTEM_H
#include <stdint.h>

enum {
    SMS_LINES = 262,                          /* per frame, 59.92 frames per second */
    SMS_CYCLES = 228,                         /* of the processor per line */
    SMS_CLOCK = 3579545,                      /* of the processor and of the sound chips, per second */

    SMS_WIDTH = 256,
    SMS_HEIGHT = 192,
    GG_WIDTH = 160,                           /* the Game Gear shows the middle of the same picture */
    GG_HEIGHT = 144,
    GG_LEFT = 48,
    GG_TOP = 24
};

/* m.buttons: a pressed one is 0 */
enum { SMS_UP = 1, SMS_DOWN = 2, SMS_LEFT = 4, SMS_RIGHT = 8, SMS_BUTTON_1 = 16, SMS_BUTTON_2 = 32 };

struct MasterSystem {
    uint8_t ram[0x2000];
    uint8_t video_ram[0x4000], colours[64], video_register[16];
    uint8_t bank[4];                          /* FFFC-FFFF: control of the cartridge RAM, banks of the three slots */

    uint16_t video_address;
    uint8_t video_command;                    /* 0 read, 1 write, 2 register, 3 colours */
    uint8_t command_low, second_byte;         /* a command has two bytes: the first one, and whether the second one is due */
    uint8_t read_buffer, colour_latch;
    uint8_t status;                           /* bit 7: the picture is finished */

    int line, lines_to_interrupt;
    uint8_t line_interrupt;                   /* wanted */
    uint8_t buttons, start;                   /* start: 1 = pressed (Game Gear) */
    long frame;

    uint8_t is_gamegear;
    uint8_t has_fm;                           /* the Master System with the FM sound unit */
    uint8_t sound_choice;                     /* port F2: 0 PSG, 1 FM, 3 both */

    uint32_t sound_checksum;                  /* over value and line of every sound command, for the tests */
    int sound_commands;

    const uint8_t *rom;
    unsigned rom_size;
    uint8_t *cartridge_ram;                   /* for saves */
    unsigned cartridge_ram_size;
};

void sms_reset(struct MasterSystem *m, const uint8_t *rom, unsigned rom_size);        /* set the cartridge RAM, is_gamegear and has_fm after it */
void sms_begin_line(struct MasterSystem *m);
int sms_interrupt(const struct MasterSystem *m);          /* does the video chip want an interrupt? */

uint8_t sms_in(struct MasterSystem *m, uint8_t port);
void sms_out(struct MasterSystem *m, uint8_t port, uint8_t value);
int sms_is_sound_port(const struct MasterSystem *m, uint8_t port);

/* The memory as the processor sees it: eight pages of 8 KB for reading.  sms_write returns 1 when the pages have changed. */
const uint8_t *sms_page(const struct MasterSystem *m, int page);
int sms_write(struct MasterSystem *m, unsigned address, uint8_t value);

/* Draws line y of the picture that the player sees: 256 or 160 colours as BBGGRR. */
void sms_draw_line(const struct MasterSystem *m, int y, uint32_t *out);
#endif
