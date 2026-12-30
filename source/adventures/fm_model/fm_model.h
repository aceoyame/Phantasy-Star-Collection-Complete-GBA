/* fm_model.h - the FM sound chip of the Mega Drive as the GBA version computes it, see fm_model.c.
 *
 *     ym_init(&chip, 13618);                  samples per second of the output
 *     ym_write(&chip, port, reg, data);       a register write, port 0 or 1
 *     ym_render(&chip, mix, n);               adds n samples (4 to 64, a multiple of 4) to mix
 *     ym_slot(...)                            228 samples with the register writes at their right places
 *
 * One step of the loudspeaker in the GBA version is 8192 in mix.
 *
 * fm_engine.s is the same in ARM code.  Both share struct Ym; the numbers in the comments are offsets that the ARM code uses, so do
 * not move anything. */
#ifndef FM_MODEL_H
#define FM_MODEL_H
#include <stdint.h>

/* state of an envelope */
enum { ATTACK, DECAY, SUSTAIN, RELEASE };

struct Operator {
    uint32_t phase, step;                     /* 0, 4: place in the wave and step per sample, 2^32 = one wave */
    int32_t gain, gain_step, gain_target;     /* 8, 12, 16: volume (32767 = full): now, per two samples, at the end of the block */
    uint16_t attenuation;                     /* 20: from 0 (loud) to 3FFh (silent), 10 bits and 6 bits behind the point */
    uint16_t sustain_level;                   /* 22: bits 5-9; bits 10-15 hold six more bits of the attenuation */
    uint8_t state, key_on;                    /* 24 */
    uint8_t attack, decay, sustain, release;  /* 26: rates, as they were written to the registers */
    uint8_t total_level, key_scale;           /* 30 */
    uint8_t detune, multiple;                 /* 32 */
    uint16_t rate;                            /* 34: attenuation per envelope tick, 1/4096 */
    uint8_t dead, changed;                    /* 36: silent until the next key-on; 37: the rate must be computed again */
    uint16_t unused;                          /* 38: always 0 */
};

struct Channel {                              /* 180 bytes */
    struct Operator op[4];                    /* 0: S1 S2 S3 S4 */
    int32_t last, before_last;                /* 160: output of S1, for very deep feedback */
    int32_t feedback_and_filter;              /* 168: low byte: feedback 0-7; above it the state of the filter */
    uint16_t frequency;                       /* 172: 11 bits */
    uint8_t block, key_code;                  /* 174: octave; octave and note for detune and key scale */
    uint8_t algorithm, feedback;              /* 176 */
    uint8_t outputs;                          /* 178: 80h left, 40h right */
    uint8_t latch;                            /* 179: high bits of the next frequency; bit 7: all four operators are dead */
};

struct Ym {
    struct Channel channel[6];
    uint32_t envelope_ticks;                  /* 1080 */
    uint32_t envelope_fraction, envelope_step;
    uint32_t step_scale;                      /* 1092: from the frequency number of the chip to the step of a phase */
    uint8_t ready, dac_on, unused[2];         /* 1096 */
};

void ym_init(struct Ym *chip, int samples_per_second);
void ym_write(struct Ym *chip, int port, int reg, int data);
void ym_render(struct Ym *chip, int32_t *mix, int count);

/* events[i] = port << 16 | register << 8 | data, at line times[i] << shift of the picture (0-261) */
void ym_slot(struct Ym *chip, const uint16_t *times, const uint32_t *events, int count, int shift, int32_t *mix);
#endif
