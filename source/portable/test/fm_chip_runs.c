/* fm_chip_runs.c - random notes with random instruments, vibrato, tremolo and repeated envelopes: ym2612_run() has to give the same
 * numbers as ym2612_sample(), and opll_run() the same as opll_sample(), and leave the chip in the same state.
 *
 *     gcc -O2 -o fm_chip_runs fm_chip_runs.c ../sound/ym2612.c ../sound/ym2413.c -lm && ./fm_chip_runs [how many writes] */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../sound/ym2413.h"
#include "../sound/ym2612.h"

static uint32_t seed = 1;

static unsigned dice(unsigned sides)
{
    seed = seed * 1664525u + 1013904223u;
    return (seed >> 8) % sides;
}

enum { LONGEST = 700 };

static int compare_opll(long writes)
{
    static struct Opll one, many;
    static int out[LONGEST];
    long samples = 0;

    opll_reset(&one);
    opll_reset(&many);
    for (long number = 0; number < writes; number++) {
        int reg = dice(5) ? 0x10 + dice(0x29) : dice(0x10);
        uint8_t value = dice(256);

        if (reg == 0x0E && dice(3))
            value &= ~0x20;                   /* drums only now and then */
        opll_write(&one, reg, value);
        opll_write(&many, reg, value);
        int length = dice(8) ? dice(60) : dice(LONGEST);
        opll_run(&many, out, length);
        for (int i = 0; i < length; i++) {
            int expected = opll_sample(&one);
            if (expected != out[i]) {
                printf("OPLL, write %ld, sample %d of %d: %d instead of %d\n", number, i, length, out[i], expected);
                return 0;
            }
        }
        if (memcmp(&one, &many, sizeof one)) {
            printf("OPLL, write %ld: the chip is in another state after %d samples\n", number, length);
            return 0;
        }
        samples += length;
    }
    printf("OPLL, the same: %ld writes, %ld samples\n", writes, samples);
    return 1;
}

int main(int count, char **words)
{
    static const uint8_t common[] = { 0x22, 0x27, 0x28, 0x28, 0x28, 0x28, 0x2A, 0x2B };
    static struct Ym2612 one, many;
    static int out[LONGEST][2];
    long writes = count > 1 ? atol(words[1]) : 300000, samples = 0;

    ym2612_reset(&one);
    ym2612_reset(&many);
    for (long number = 0; number < writes; number++) {
        int is_common = dice(3) == 0, half = is_common ? 0 : dice(2), reg = is_common ? common[dice(sizeof common)] : 0x30 + dice(0x88);
        uint8_t value = dice(256);

        if (reg >= 0x90 && reg < 0xA0 && dice(4))
            value &= 7;                       /* repeated envelopes are rare */
        if (reg >= 0x40 && reg < 0x50 && dice(2))
            value &= 0x1F;
        ym2612_write(&one, half, reg, value);
        ym2612_write(&many, half, reg, value);
        int length = dice(8) ? dice(40) : dice(LONGEST);
        ym2612_run(&many, out, length);
        for (int i = 0; i < length; i++) {
            int expected[2];
            ym2612_sample(&one, expected);
            if (memcmp(expected, out[i], sizeof expected)) {
                printf("write %ld, sample %d of %d: %d %d instead of %d %d\n", number, i, length, out[i][0], out[i][1], expected[0], expected[1]);
                return 1;
            }
        }
        if (memcmp(&one, &many, sizeof one)) {
            printf("write %ld: the chip is in another state after %d samples\n", number, length);
            return 1;
        }
        samples += length;
    }
    printf("YM2612, the same: %ld writes, %ld samples\n", writes, samples);
    return !compare_opll(writes);
}
