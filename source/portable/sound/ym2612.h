/* ym2612.h - the FM sound chip of the Mega Drive, also called OPN2.
 *
 *     ym2612_reset(&chip);
 *     ym2612_write(&chip, half, reg, value);     half 0: channels 1 to 3 and what all have in common; half 1: channels 4 to 6
 *     ym2612_sample(&chip, out);                 out[0] left, out[1] right; 53,267 times per second (its clock / 144)
 *     ym2612_run(&chip, out, samples);           the same for many samples between two writes, and much faster
 *
 * The two timers of the chip make no sound; they are in megadrive/sound.c. */
#ifndef YM2612_H
#define YM2612_H
#include <stdint.h>

enum { YM2612_CLOCKS_PER_SAMPLE = 144, YM2612_LOUDEST = 8191 /* one channel */ };

struct Ym2612Operator {
    uint32_t phase;                           /* 20 bits: 10 for the place in the wave, 10 behind the point */
    uint16_t attenuation;                     /* 0 loud to 1023 silent, in steps of 0.094 dB */
    uint8_t state, key;
    uint8_t turned;                           /* the envelope is upside down, see "envelopes of the PSG" */
};

struct Ym2612 {
    uint8_t reg[2][0x100];
    uint16_t frequency[6];                    /* octave in bits 11-13, note in bits 0-10 */
    uint16_t own_frequency[3];                /* channel 3 can give its first three operators frequencies of their own */
    uint8_t high, own_high;                   /* upper bits of a frequency wait here until the lower ones are written */
    struct Ym2612Operator op[6][4];
    int16_t first[6][2];                      /* the last two outputs of the first operator */
    int16_t delayed[6];                       /* an output that another operator only gets in the next sample */
    uint32_t envelope_time;
    uint8_t thirds;                           /* envelopes move in every third sample */
    uint8_t vibrato_time, vibrato_step;       /* the slow oscillator for vibrato and tremolo: samples in this step; step 0-127 */
};

void ym2612_reset(struct Ym2612 *chip);
void ym2612_write(struct Ym2612 *chip, int half, int reg, uint8_t value);
void ym2612_sample(struct Ym2612 *chip, int out[2]);
void ym2612_run(struct Ym2612 *chip, int (*out)[2], int samples);
#endif
