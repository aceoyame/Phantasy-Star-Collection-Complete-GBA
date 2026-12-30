/* sound.h - both sound chips of the Mega Drive together, as samples for a loudspeaker, and the two timers of the FM chip.
 *
 * "now" is always the time in cycles of the 68000 since the start; the chips are computed up to there before they change. */
#ifndef MD_SOUND_H
#define MD_SOUND_H
#include "../sound/loudspeaker.h"
#include "../sound/psg.h"
#include "../sound/ym2612.h"

enum { MD_CLOCK = 7670454 };                  /* cycles of the 68000 per second */

struct MdTimer {
    uint32_t period;                          /* in samples of the chip */
    uint64_t next;                            /* when it is over */
    uint8_t runs, flag;
};

struct MdSound {
    struct Ym2612 fm;
    struct Psg psg;
    uint64_t computed;                        /* up to here */
    int psg_time;                             /* that has not been enough for a step of the PSG */
    struct Loudspeaker loudspeaker;

    uint8_t fm_register[2];                   /* the chosen one, for each half of the chip */
    uint8_t timer_control;
    struct MdTimer timer[2];
};

void md_sound_reset(struct MdSound *s, int samples_per_second);
void md_sound_begin_frame(struct MdSound *s, int16_t *out);
int md_sound_end_frame(struct MdSound *s, uint64_t now);              /* returns the number of samples, left and right */

void md_sound_write_fm(struct MdSound *s, int port, uint8_t value, uint64_t now);     /* port 0 to 3, as at A04000 */
uint8_t md_sound_read_fm(struct MdSound *s, uint64_t now);
void md_sound_write_psg(struct MdSound *s, uint8_t value, uint64_t now);
#endif
