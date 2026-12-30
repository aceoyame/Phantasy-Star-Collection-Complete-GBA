/* megadrive.h - the Mega Drive around its two processors.
 *
 * The 68000 runs the game, the Z80 its sound driver.  Both programs are translated C (m68000/, z80/). */
#ifndef MEGADRIVE_H
#define MEGADRIVE_H
#include <stddef.h>
#include "../m68000/m68k.h"
#include "eeprom.h"
#include "sound.h"
#include "vdp.h"

struct Z80Program;

/* md.buttons: 1 = pressed */
enum { MD_UP = 1, MD_DOWN = 2, MD_LEFT = 4, MD_RIGHT = 8, MD_B = 16, MD_C = 32, MD_A = 64, MD_START = 128 };

struct MegaDrive {
    struct Vdp vdp;
    struct MdSound sound;
    struct Eeprom eeprom;                     /* on the cartridge of the text adventures */
    uint8_t z80_ram[0x2000];
    uint8_t extra_ram[0x400];                 /* not in a real console: the 68000 finds here what our own code wants to show it */
    uint8_t buttons;
    uint8_t shows_second_half;                /* the controller has eight buttons, but only six wires for them */
    uint8_t port_control[3];
    uint8_t z80_stands_still, z80_in_reset;   /* the 68000 has taken its bus; holds it in reset */
    uint8_t z80_interrupt;                    /* wanted, for one line per frame */
    uint32_t z80_bank;                        /* of the 68000's memory, at 8000-FFFF */
    uint8_t battery[0x2000];                  /* memory on the cartridge that a battery keeps, if there is one */
    uint8_t has_battery;
    uint8_t shows_battery;                    /* at 200000 */
    uint8_t battery_changed;                  /* frames until the game has surely finished writing; 0: nothing new */

    int line;                                 /* of the picture */
    int line_cycles;                          /* of the 68000 in this line: 488 or 489 */
    int clock_rest;
    uint64_t line_begins;                     /* time in cycles of the 68000 since the start */
    uint64_t z80_time;                        /* up to here the Z80 has run, times 7 / 15 */
    uint32_t z80_rest;
    long frame;
};

extern struct MegaDrive md;

/* rom: words in the byte order of this computer.  driver: the program of the Z80. */
void md_reset(const u16 *rom, u32 size, const struct M68kProgram *program, const struct Z80Program *driver);

/* For the changes of the collection: at some places of its program (HOOK in m68k.h) the game calls this.  0: nothing is there.  To
 * be called after md_reset(). */
void md_set_hook(int (*hook)(u32 address));
int md_wait_here(u32 address);                /* the hook returns this: the program stays at its place until the next line */

/* One frame.  picture: 320 x 224 colours as 0xBBGGRR (a picture of 256 columns stands in the middle of it); sound: left, right;
 * returns the number of samples. */
int md_run_frame(uint8_t buttons, uint32_t *picture, int16_t *sound);

/* One frame in which the 68000 does nothing: the picture stands still, the sound goes on. */
int md_stand_still(uint32_t *picture, int16_t *sound);

/* Calls visit() for every piece of memory that holds the state of the machine between two frames. */
void md_visit_state(void (*visit)(void *memory, size_t size));
void md_state_restored(void);                 /* after visit() has written into them */

enum { MD_EXTRA_RAM = 0x900000 };             /* address of md.extra_ram; nothing is there in a real console */

/* The cartridge has md.battery, at the odd addresses from 200001 on.  Without this call there is the chip md.eeprom.  To be called
 * after md_reset(). */
void md_use_battery(void);
int md_battery_is_ready(void);                /* after a frame: something was written before it, and nothing in it */

/* The parts of md_run_frame, and the bus of the 68000: for the comparison with the original. */
extern int md_draws;                          /* 0: the lines are not drawn, because nobody will see them */
void md_begin_frame(uint8_t buttons, int16_t *sound);
void md_run_line(void);
int md_end_frame(void);
u32 md_read(u32 address, int size);
void md_write(u32 address, int size, u32 value);
int md_interrupt_level(void);
void md_interrupt_begins(int level);
#endif
