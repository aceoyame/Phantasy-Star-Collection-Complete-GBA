/* fm_chip.c - plays random notes with random instruments on the FM chip of the Mega Drive (sound/ym2612.c) and compares a checksum
 * of the sound with the known one.
 *
 *     gcc -O2 -o fm_chip fm_chip.c ../sound/ym2612.c -lm && ./fm_chip
 *
 * The known one was computed by the chip of the emulator Genesis Plus GX (setting "enhanced"), which got the same writes at the same
 * moments: with its core/sound/ym2612.c this program is built with  -DREFERENCE='"PATH/ym2612.c"'.  Vibrato, repeated envelopes and
 * the separate frequencies of channel 3 are not in this test; there the two differ in the last bits. */
#include <stdint.h>
#include <stdio.h>

#define KNOWN 0x2FD1D23Bu

#ifdef REFERENCE
#include REFERENCE

static void chip_reset(void)
{
    YM2612Init();
    YM2612Config(2);
    YM2612ResetChip();
}

static void chip_write(int half, int reg, int value)
{
    YM2612Write(half * 2, reg);
    YM2612Write(half * 2 + 1, value);
}

static void chip_sample(int out[2])
{
    out[0] = out[1] = 0;
    YM2612Update(out, 1);
}
#else
#include "../sound/ym2612.h"

static struct Ym2612 chip;

static void chip_reset(void)
{
    ym2612_reset(&chip);
}

static void chip_write(int half, int reg, int value)
{
    ym2612_write(&chip, half, reg, value);
}

static void chip_sample(int out[2])
{
    ym2612_sample(&chip, out);
}
#endif

static uint32_t checksum = 2166136261u;

static void play(int samples)
{
    while (samples--) {
        int out[2];
        chip_sample(out);
        for (int side = 0; side < 2; side++)
            checksum = (checksum ^ (uint32_t)out[side]) * 16777619u;
    }
}

static int random_number(int limit)
{
    static uint64_t seed = 1;

    seed = seed * 6364136223846793005u + 1442695040888963407u;
    return (int)((seed >> 33) % (unsigned)limit);
}

/* a register write, then the sound goes on: no two writes in the same sample */
static void write(int half, int reg, int value)
{
    chip_write(half, reg, value);
    play(1);
}

static void new_note(int half, int channel)
{
    int frequency = random_number(2048), octave = random_number(8);

    write(half, 0xA4 + channel, octave << 3 | frequency >> 8);
    write(half, 0xA0 + channel, frequency & 255);
    write(0, 0x28, random_number(16) << 4 | half << 2 | channel);
}

static void new_instrument_setting(int half, int channel)
{
    int reg = 0x30 + 16 * random_number(6) + 4 * random_number(4) + channel, value = random_number(256);

    if ((reg & 0xF0) == 0x40)                 /* volume: mostly loud */
        value = random_number(4) ? random_number(60) : 127;
    if ((reg & 0xF0) == 0x60)
        value &= 0x1F;                        /* without tremolo */
    write(half, reg, value);
}

int main(void)
{
    enum { EVENTS = 20000 };

    chip_reset();
    for (int half = 0; half < 2; half++)
        for (int reg = 0x30; reg < 0xA0; reg++)
            if ((reg & 3) != 3)
                write(half, reg, 0);
    for (int event = 0; event < EVENTS; event++) {
        int half = random_number(2), channel = random_number(3), kind = random_number(12);
        if (kind < 4)
            new_note(half, channel);
        else if (kind < 5)
            write(half, 0xB0 + channel, random_number(64));                      /* how the operators are connected */
        else if (kind < 6)
            write(half, 0xB4 + channel, random_number(4) << 6);                  /* left, right */
        else
            new_instrument_setting(half, channel);
        play(random_number(120));
    }
    printf("%08X %s\n", (unsigned)checksum, checksum == KNOWN ? "as expected" : "DIFFERENT");
    return checksum != KNOWN;
}
