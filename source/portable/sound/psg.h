/* psg.h - the sound chip SN76489 of Master System, Game Gear and Mega Drive: three square waves and a noise. */
#ifndef PSG_H
#define PSG_H
#include <stdint.h>

enum { PSG_CLOCKS_PER_STEP = 16, PSG_LOUDEST = 8192 /* one channel */ };

struct Psg {
    uint16_t tone[3];                         /* half waves, in steps of the chip */
    uint16_t counter[4];
    uint8_t volume[4];                        /* 0 loud to 15 silent */
    uint8_t output[4];
    uint8_t noise;                            /* bits 0-1 speed, bit 2 white noise */
    uint8_t latch;                            /* the last command: channel in bits 5-6, bit 4 = volume */
    uint8_t stereo;                           /* Game Gear: bits 4-7 left, 0-3 right */
    uint16_t shift_register;
};

void psg_reset(struct Psg *p);
void psg_write(struct Psg *p, uint8_t value);
void psg_step(struct Psg *p);                 /* 3,579,545 / 16 times per second */
int psg_quiet(const struct Psg *p);           /* for so many steps from now on the level stays the same */
void psg_skip(struct Psg *p, int steps);      /* the same as so many psg_step(), at most psg_quiet() */
int psg_left(const struct Psg *p);
int psg_right(const struct Psg *p);
#endif
