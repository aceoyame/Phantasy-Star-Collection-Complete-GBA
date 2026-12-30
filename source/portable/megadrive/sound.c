/* sound.c - see sound.h */
#include <string.h>
#include "sound.h"

void md_sound_reset(struct MdSound *s, int samples_per_second)
{
    memset(s, 0, sizeof *s);
    ym2612_reset(&s->fm);
    psg_reset(&s->psg);
    loudspeaker_reset(&s->loudspeaker, MD_CLOCK / YM2612_CLOCKS_PER_SAMPLE, samples_per_second);
    s->timer[0].period = 1024;
    s->timer[1].period = 256 * 16;
}

/* ---- computing samples ------------------------------------------------------------------------------------------------------- */

/* The average level of the PSG during one sample of the FM chip.  Its clock is 7/15 of that of the 68000.  level: the present one, or -1
 * if it is not known; it stays the same for most samples. */
static int psg_level(struct MdSound *s, int *level)
{
    enum { ONE_STEP = PSG_CLOCKS_PER_STEP * 15 };
    int sum = 0, steps;

    s->psg_time += YM2612_CLOCKS_PER_SAMPLE * 7;
    steps = s->psg_time / ONE_STEP;
    s->psg_time -= steps * ONE_STEP;
    if (steps <= psg_quiet(&s->psg)) {
        psg_skip(&s->psg, steps);
        if (*level < 0)
            *level = psg_left(&s->psg);
        return *level;
    }
    for (int i = 0; i < steps; i++) {
        psg_step(&s->psg);
        sum += *level = psg_left(&s->psg);
    }
    return sum / steps;
}

static void catch_up(struct MdSound *s, uint64_t now)
{
    enum { FM_LEVEL = 2, AT_ONCE = 128 };                 /* four times as loud as a channel of the PSG, as in the real machine */
    int fm[AT_ONCE][2], level = -1;

    while (s->computed + YM2612_CLOCKS_PER_SAMPLE <= now) {
        uint64_t due = (now - s->computed) / YM2612_CLOCKS_PER_SAMPLE;
        int samples = due < AT_ONCE ? (int)due : AT_ONCE;

        ym2612_run(&s->fm, fm, samples);
        for (int i = 0; i < samples; i++) {
            int psg = psg_level(s, &level);
            loudspeaker_put(&s->loudspeaker, fm[i][0] * FM_LEVEL + psg, fm[i][1] * FM_LEVEL + psg);
        }
        s->computed += (uint64_t)samples * YM2612_CLOCKS_PER_SAMPLE;
    }
}

void md_sound_begin_frame(struct MdSound *s, int16_t *out)
{
    loudspeaker_begin(&s->loudspeaker, out);
}

int md_sound_end_frame(struct MdSound *s, uint64_t now)
{
    catch_up(s, now);
    return s->loudspeaker.count;
}

/* ---- timers: they set a flag again and again, by which the sound programs keep their rhythm ------------------------------------ */

static void run_timers(struct MdSound *s, uint64_t now)
{
    for (int i = 0; i < 2; i++) {
        struct MdTimer *t = &s->timer[i];
        while (t->runs && now >= t->next) {
            t->next += (uint64_t)t->period * YM2612_CLOCKS_PER_SAMPLE;
            if (s->timer_control >> (2 + i) & 1)
                t->flag = 1;
        }
    }
}

static void write_timer(struct MdSound *s, int reg, uint8_t value, uint64_t now)
{
    static const uint8_t runs_bit[2] = { 1, 2 }, clear_bit[2] = { 0x10, 0x20 };
    uint32_t a = 1024 - s->timer[0].period;

    run_timers(s, now);
    switch (reg) {
    case 0x24:
        s->timer[0].period = 1024 - ((a & 3) | value << 2);
        break;
    case 0x25:
        s->timer[0].period = 1024 - ((a & 0x3FC) | (value & 3));
        break;
    case 0x26:
        s->timer[1].period = (256 - value) * 16;
        break;
    default:
        s->timer_control = value;
        for (int i = 0; i < 2; i++) {
            struct MdTimer *t = &s->timer[i];
            int runs = (value & runs_bit[i]) != 0;
            if (runs && !t->runs)
                t->next = now + (uint64_t)t->period * YM2612_CLOCKS_PER_SAMPLE;
            t->runs = runs;
            if (value & clear_bit[i])
                t->flag = 0;
        }
    }
}

/* ---- the ports --------------------------------------------------------------------------------------------------------------------- */

void md_sound_write_fm(struct MdSound *s, int port, uint8_t value, uint64_t now)
{
    int half = port >> 1 & 1;

    if (!(port & 1)) {
        s->fm_register[half] = value;
        return;
    }
    if (half == 0 && s->fm_register[0] >= 0x24 && s->fm_register[0] <= 0x27)
        write_timer(s, s->fm_register[0], value, now);
    catch_up(s, now);
    ym2612_write(&s->fm, half, s->fm_register[half], value);
}

uint8_t md_sound_read_fm(struct MdSound *s, uint64_t now)
{
    run_timers(s, now);
    return s->timer[0].flag | s->timer[1].flag << 1;
}

void md_sound_write_psg(struct MdSound *s, uint8_t value, uint64_t now)
{
    catch_up(s, now);
    psg_write(&s->psg, value);
}
