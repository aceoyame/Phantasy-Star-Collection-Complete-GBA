/* ym2413.h - the FM chip of the Master System's FM unit, also called OPLL: the music of Phantasy Star I in Japan.
 *
 *     opll_reset(&chip);
 *     opll_write(&chip, reg, value);
 *     level = opll_sample(&chip);            49,716 times per second (its clock / 72) */
#ifndef YM2413_H
#define YM2413_H
#include <stdint.h>

enum { OPLL_CLOCKS_PER_SAMPLE = 72, OPLL_LOUDEST = 2047 /* one channel */ };

struct OpllOperator {
    uint32_t phase;                           /* 19 bits: 10 for the place in the wave, 9 behind the point */
    uint8_t attenuation;                      /* 0 loud to 127 silent, in steps of 0.375 dB */
    uint8_t state, key;
    int16_t output, before;                   /* the last two outputs */
};

struct Opll {
    uint8_t reg[0x40];
    struct OpllOperator op[18];               /* two for each of the nine channels: modulator, carrier */
    uint32_t time;                            /* in samples */
    uint32_t noise;
};

void opll_reset(struct Opll *chip);
void opll_write(struct Opll *chip, int reg, uint8_t value);
int opll_sample(struct Opll *chip);
void opll_run(struct Opll *chip, int *out, int samples);                 /* the same for many samples between two writes, and faster */
#endif
