/* loudspeaker.c - see loudspeaker.h */
#include <string.h>
#include "loudspeaker.h"

enum { WHOLE = 65536, SLOW = 1024 };

void loudspeaker_reset(struct Loudspeaker *l, int levels, int samples)
{
    memset(l, 0, sizeof *l);
    l->share = (int)((int64_t)samples * WHOLE / levels);
}

void loudspeaker_begin(struct Loudspeaker *l, int16_t *out)
{
    l->out = out;
    l->count = 0;
}

static int16_t limited(int value)
{
    return value > 32767 ? 32767 : value < -32768 ? -32768 : value;
}

static void finish_sample(struct Loudspeaker *l)
{
    for (int side = 0; side < 2; side++) {
        int level = (int)(l->sum[side] / WHOLE);
        l->middle[side] += level - l->middle[side] / SLOW;
        if (l->out)
            l->out[2 * l->count + side] = limited(level - l->middle[side] / SLOW);
    }
    l->count++;
}

void loudspeaker_put_many(struct Loudspeaker *l, int left, int right, int count)
{
    while (count > 0) {
        int whole = (WHOLE - 1 - l->filled) / l->share;   /* so many do not finish a sample */

        if (whole > count)
            whole = count;
        if (whole > 0) {
            l->sum[0] += (int64_t)left * (l->share * whole);
            l->sum[1] += (int64_t)right * (l->share * whole);
            l->filled += l->share * whole;
            count -= whole;
        }
        if (count > 0) {
            loudspeaker_put(l, left, right);
            count--;
        }
    }
}

void loudspeaker_put(struct Loudspeaker *l, int left, int right)
{
    int missing = WHOLE - l->filled, part = l->share < missing ? l->share : missing, rest = l->share - part;

    l->sum[0] += (int64_t)left * part;
    l->sum[1] += (int64_t)right * part;
    l->filled += part;
    if (l->filled < WHOLE)
        return;
    finish_sample(l);
    l->sum[0] = (int64_t)left * rest;
    l->sum[1] = (int64_t)right * rest;
    l->filled = rest;
}
