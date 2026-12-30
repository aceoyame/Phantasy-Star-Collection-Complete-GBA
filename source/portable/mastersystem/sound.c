/* sound.c - see sound.h.  The chips run at their own speeds. */
#include <string.h>
#include "mastersystem.h"
#include "sound.h"

enum {
    TICK = 8,                                 /* clocks; both chips need a multiple of it */
    PSG_TICKS = PSG_CLOCKS_PER_STEP / TICK,
    FM_TICKS = OPLL_CLOCKS_PER_SAMPLE / TICK,
    TICKS_PER_SECOND = SMS_CLOCK / TICK
};

enum { FM_REGISTER = 0xF0, FM_VALUE = 0xF1, FM_CHOICE = 0xF2, STEREO = 6 };

void sms_sound_reset(struct SmsSound *s, int samples_per_second)
{
    memset(s, 0, sizeof *s);
    psg_reset(&s->psg);
    opll_reset(&s->fm);
    loudspeaker_reset(&s->loudspeaker, TICKS_PER_SECOND, samples_per_second);
}

void sms_sound_out(struct SmsSound *s, uint8_t port, uint8_t value)
{
    switch (port) {
    case STEREO:
        s->psg.stereo = value;
        break;
    case FM_REGISTER:
        s->fm_register = value;
        break;
    case FM_VALUE:
        opll_write(&s->fm, s->fm_register, value);
        break;
    case FM_CHOICE:
        s->choice = value & 3;
        break;
    default:
        psg_write(&s->psg, value);
    }
}

/* From one change of a chip to the next one the levels stay the same. */
void sms_sound_run(struct SmsSound *s, int clocks)
{
    enum { AT_ONCE = 64 };
    int fm[AT_ONCE], fm_left = 0, next = 0, ticks;

    s->clocks += clocks;
    ticks = s->clocks / TICK;
    s->clocks -= ticks * TICK;
    while (ticks > 0) {
        int to_psg = PSG_TICKS - s->ticks % PSG_TICKS, to_fm = FM_TICKS - s->ticks % FM_TICKS, left = 0, right = 0;
        int to_change = to_psg + psg_quiet(&s->psg) * PSG_TICKS, now;       /* ticks to the one in which the PSG changes */

        /* in the ticks before the next change everything is as it was in the last one */
        now = to_change - 1;
        if ((s->choice & 1) && to_fm - 1 < now)
            now = to_fm - 1;
        if (now > ticks)
            now = ticks;
        if (now > 0) {
            int steps = now >= to_psg ? 1 + (now - to_psg) / PSG_TICKS : 0;
            psg_skip(&s->psg, steps);
            s->ticks = (s->ticks + now) % (PSG_TICKS * FM_TICKS);
        } else {
            now = 1;
            s->ticks = (s->ticks + 1) % (PSG_TICKS * FM_TICKS);
            if (s->ticks % PSG_TICKS == 0)
                psg_step(&s->psg);
            if (s->ticks % FM_TICKS == 0 && (s->choice & 1)) {
                if (!fm_left) {
                    fm_left = 1 + (ticks - 1) / FM_TICKS;             /* so many until the end */
                    if (fm_left > AT_ONCE)
                        fm_left = AT_ONCE;
                    opll_run(&s->fm, fm, fm_left);
                    next = 0;
                }
                s->fm_level = fm[next++] * 7 / 2;         /* the balance between the two chips is that of the GBA version */
                fm_left--;
            }
        }
        if (s->choice != 1) {                             /* 1 = only FM */
            left = psg_left(&s->psg);
            right = psg_right(&s->psg);
        }
        if (s->choice & 1) {
            left += s->fm_level;
            right += s->fm_level;
        }
        loudspeaker_put_many(&s->loudspeaker, left, right, now);
        ticks -= now;
    }
}
