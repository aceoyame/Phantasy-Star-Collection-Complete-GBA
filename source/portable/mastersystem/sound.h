/* sound.h - both sound chips of a Master System together, or the one of a Game Gear, as samples for a loudspeaker. */
#ifndef SMS_SOUND_H
#define SMS_SOUND_H
#include "../sound/loudspeaker.h"
#include "../sound/psg.h"
#include "../sound/ym2413.h"

struct SmsSound {
    struct Psg psg;
    struct Opll fm;
    uint8_t fm_register, choice;              /* ports F0 and F2 */
    int clocks, ticks;                        /* clocks that are left over; ticks since the start, for the chips */
    int fm_level;
    struct Loudspeaker loudspeaker;           /* takes the samples of a frame, see there */
};

void sms_sound_reset(struct SmsSound *s, int samples_per_second);
void sms_sound_out(struct SmsSound *s, uint8_t port, uint8_t value);          /* a write to a sound port */
void sms_sound_run(struct SmsSound *s, int clocks);
#endif
