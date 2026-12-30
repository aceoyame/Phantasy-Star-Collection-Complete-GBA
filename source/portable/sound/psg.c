/* psg.c - the sound chip SN76489. */
#include <string.h>
#include "psg.h"

void psg_reset(struct Psg *p)
{
    memset(p, 0, sizeof *p);
    for (int i = 0; i < 4; i++) {
        p->volume[i] = 15;
        p->output[i] = 1;
        p->counter[i] = 1;
    }
    p->stereo = 0xFF;
    p->shift_register = 0x8000;
}

void psg_write(struct Psg *p, uint8_t value)
{
    int is_command = value & 0x80, channel;

    if (is_command)
        p->latch = value;
    channel = p->latch >> 5 & 3;
    if (p->latch & 0x10)
        p->volume[channel] = value & 15;
    else if (channel == 3) {
        p->noise = value & 7;
        p->shift_register = 0x8000;
    } else if (is_command)
        p->tone[channel] = (p->tone[channel] & 0x3F0) | (value & 15);
    else
        p->tone[channel] = (p->tone[channel] & 15) | (value & 0x3F) << 4;
}

/* Counts down.  Returns 1 at the end of a half wave. */
static int is_over(uint16_t *counter)
{
    (*counter)--;
    return *counter == 0 || *counter == 0xFFFF;
}

static void step_noise(struct Psg *p)
{
    int speed = p->noise & 3;

    p->counter[3] = speed == 3 ? (p->tone[2] ? p->tone[2] : 1) : 16 << speed;       /* speed 3: that of the third tone */
    p->output[3] ^= 1;
    if (p->output[3]) {
        int bit = p->noise & 4 ? (p->shift_register ^ p->shift_register >> 3) & 1 : p->shift_register & 1;
        p->shift_register = p->shift_register >> 1 | bit << 15;
    }
}

void psg_step(struct Psg *p)
{
    for (int i = 0; i < 3; i++)
        if (is_over(&p->counter[i])) {
            p->counter[i] = p->tone[i] ? p->tone[i] : 1;
            p->output[i] = p->tone[i] < 2 ? 1 : p->output[i] ^ 1;       /* the shortest wave is a constant level: speech */
        }
    if (is_over(&p->counter[3]))
        step_noise(p);
}

/* After so many steps something changes for the first time. */
static int until_next(const struct Psg *p)
{
    int least = 0x10000;

    for (int i = 0; i < 4; i++) {
        int steps = p->counter[i] ? p->counter[i] : 1;
        least = steps < least ? steps : least;
    }
    return least;
}

int psg_quiet(const struct Psg *p)
{
    return until_next(p) - 1;
}

void psg_skip(struct Psg *p, int steps)
{
    for (int i = 0; i < 4; i++)
        p->counter[i] -= steps;
}

/* channels: a bit for each one that is heard */
static int level(const struct Psg *p, int channels)
{
    static const int16_t loudness[16] = { PSG_LOUDEST, 6507, 5169, 4106, 3261, 2591, 2058, 1635, 1298, 1031, 819, 651, 517, 411, 326, 0 };
    int sum = 0;

    for (int i = 0; i < 4; i++)
        if ((channels >> i & 1) && (i < 3 ? p->output[i] : p->shift_register & 1))
            sum += loudness[p->volume[i]];
    return sum;
}

int psg_left(const struct Psg *p)
{
    return level(p, p->stereo >> 4);
}

int psg_right(const struct Psg *p)
{
    return level(p, p->stereo & 15);
}
