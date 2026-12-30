/* loudspeaker.h - turns what sound chips give, at whatever rate, into samples for a loudspeaker.
 *
 * A sample is the average of everything that falls into its time.  A level that never changes cannot be heard, and it is taken away,
 * as the condensers in a real console do. */
#ifndef LOUDSPEAKER_H
#define LOUDSPEAKER_H
#include <stdint.h>

struct Loudspeaker {
    int share;                                /* how much of a sample one level fills, 65536 = all */
    int filled;                               /* how much of the next sample is there */
    int64_t sum[2];                           /* left, right */
    int32_t middle[2];                        /* the slow average, times 1024 */
    int16_t *out;                             /* 0: nobody listens */
    int count;                                /* samples since loudspeaker_begin() */
};

/* levels: so many come in every second, more than samples go out */
void loudspeaker_reset(struct Loudspeaker *l, int levels, int samples);
void loudspeaker_begin(struct Loudspeaker *l, int16_t *out);          /* where the next samples go */
void loudspeaker_put(struct Loudspeaker *l, int left, int right);
void loudspeaker_put_many(struct Loudspeaker *l, int left, int right, int count);         /* the same level again and again */
#endif
