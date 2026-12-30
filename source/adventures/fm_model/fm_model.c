/* fm_model.c - the FM sound chip of the Mega Drive as the GBA version computes it.
 *
 * It is a model of fm_engine.s that a person can read and change: both give the same numbers.  It is not in the ROM.  The portable
 * version has more time and computes the chip exactly (portable/sound/ym2612.c).
 *
 * The chip has six channels with four operators each.  An operator is a sine wave whose volume follows an envelope (attack,
 * decay, sustain, release).  Operators either go to the loudspeaker ("carriers") or push the phase of another operator to and
 * fro ("modulators"); which one does what is one of eight patterns, the "algorithm".
 *
 * The original computes 53,267 samples per second.  This version computes only as many as the output needs, in blocks of up to
 * 64 samples: the envelope is exact at the ends of a block and the volume moves in a straight line in between.  Key-ons cut
 * the blocks, so attacks start on time.  Differences to an exact emulation: docs/reference/FM_R4.md.
 *
 * Not here, because none of the games uses it: vibrato and tremolo (LFO), SSG-EG, the separate frequencies of channel 3. */
#include <string.h>
#include "fm_model.h"
#include "fm_model_tables.h"

#define CHIP_CLOCK 7670453
#define ROTATE_RIGHT(x, n) ((x) >> (n) | (x) << (32 - (n)))

/* from this volume on an operator is worth computing */
enum { HEARD_AS_MODULATOR = 48, HEARD_AS_CARRIER = 128 };

static const uint8_t note_of_frequency[16] = { 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 3, 3, 3, 3, 3, 3 };
static const uint8_t detune_steps[8] = { 16, 17, 19, 20, 22, 24, 27, 29 };
static const uint8_t operator_order[4] = { 0, 2, 1, 3 };         /* registers come in the order S1 S3 S2 S4 */
static const uint8_t carriers[8] = { 8, 8, 8, 8, 10, 14, 14, 15 };      /* per algorithm; bit 0 = S1 */

/* where operators read and write */
enum { NONE, A, B, MIX };                     /* buffer A, buffer B, the output */

enum { WRITE, ADD_TO_MIX, ADD };

struct Route {
    uint8_t source, target, how;
};

/* What the four operators of each algorithm do, in the order of their computation.  The last two are algorithms 4 and 1 with
 * the carriers in buffer A, for the instruments that go through the filter. */
static const struct Route routes[10][4] = {
    { { NONE, A, WRITE }, { A, B, WRITE }, { B, A, WRITE }, { A, MIX, ADD_TO_MIX } },
    { { NONE, A, WRITE }, { NONE, A, ADD }, { A, B, WRITE }, { B, MIX, ADD_TO_MIX } },
    { { NONE, A, WRITE }, { NONE, B, WRITE }, { B, A, ADD }, { A, MIX, ADD_TO_MIX } },
    { { NONE, A, WRITE }, { A, B, WRITE }, { NONE, B, ADD }, { B, MIX, ADD_TO_MIX } },
    { { NONE, A, WRITE }, { A, MIX, ADD_TO_MIX }, { NONE, B, WRITE }, { B, MIX, ADD_TO_MIX } },
    { { NONE, A, WRITE }, { A, MIX, ADD_TO_MIX }, { A, MIX, ADD_TO_MIX }, { A, MIX, ADD_TO_MIX } },
    { { NONE, A, WRITE }, { A, MIX, ADD_TO_MIX }, { NONE, MIX, ADD_TO_MIX }, { NONE, MIX, ADD_TO_MIX } },
    { { NONE, MIX, ADD_TO_MIX }, { NONE, MIX, ADD_TO_MIX }, { NONE, MIX, ADD_TO_MIX }, { NONE, MIX, ADD_TO_MIX } },
    { { NONE, A, WRITE }, { A, A, WRITE }, { NONE, B, WRITE }, { B, A, ADD } },
    { { NONE, A, WRITE }, { NONE, A, ADD }, { A, B, WRITE }, { B, A, WRITE } },
};

void ym_init(struct Ym *chip, int samples_per_second)
{
    uint64_t rate = samples_per_second;

    memset(chip, 0, sizeof *chip);
    /* the chip makes one sample per 144 clocks and one envelope tick per 432; both rounded, 16 bits behind the point */
    chip->step_scale = (uint32_t)(((uint64_t)4096 * CHIP_CLOCK * 65536 + 72 * rate) / (144 * rate));
    chip->envelope_step = (uint32_t)(((uint64_t)CHIP_CLOCK * 64 * 65536 + 216 * rate) / (432 * rate));
    chip->ready = 1;
    for (int c = 0; c < 6; c++) {
        chip->channel[c].outputs = 0xC0;
        for (int o = 0; o < 4; o++) {
            struct Operator *op = &chip->channel[c].op[o];
            op->attenuation = 0xFF00;
            op->state = RELEASE;
            op->changed = 1;
        }
    }
}

/* ---- register writes ---------------------------------------------------------------------------------------------- */

static void compute_step(struct Ym *chip, struct Channel *ch, struct Operator *op)
{
    uint32_t base = ((uint32_t)ch->frequency << ch->block) >> 1, detune = 0;
    int amount = op->detune & 3;

    if (amount) {
        int key_code = ch->key_code > 28 ? 28 : ch->key_code;
        int octave = (key_code >> 2) + 9 + (amount == 1 ? 0 : amount);
        detune = detune_steps[(octave & 1) << 2 | (key_code & 3)] >> (9 - (octave >> 1));
    }
    base = (op->detune & 4 ? base - detune : base + detune) & 0x1FFFF;
    uint32_t times_two = op->multiple ? op->multiple * 2 : 1;                   /* multiple 0 means one half */
    uint32_t chip_step = ((base * times_two) >> 1) & 0xFFFFF;
    op->step = (uint32_t)(((uint64_t)chip_step * chip->step_scale) >> 16);
}

static void frequency_changed(struct Ym *chip, struct Channel *ch)
{
    int key_code = ch->block << 2 | note_of_frequency[ch->frequency >> 7 & 15];

    if (key_code != ch->key_code) {
        ch->key_code = key_code;
        for (int o = 0; o < 4; o++)
            ch->op[o].changed = 1;
    }
    for (int o = 0; o < 4; o++)
        compute_step(chip, ch, &ch->op[o]);
}

/* The real rate (0-63) of an envelope: higher notes are faster. */
static int effective_rate(const struct Channel *ch, const struct Operator *op, int rate)
{
    if (!rate)
        return 0;
    rate = 2 * rate + (ch->key_code >> (op->key_scale ^ 3));
    return rate > 63 ? 63 : rate;
}

static void key_on(struct Channel *ch, struct Operator *op)
{
    if (op->key_on)
        return;
    op->key_on = 1;
    op->phase = 0;
    op->state = ATTACK;
    op->changed = 1;
    if (effective_rate(ch, op, op->attack) >= 62) {       /* at once */
        op->attenuation = 0;
        op->state = DECAY;
    }
}

static void key_off(struct Operator *op)
{
    if (!op->key_on)
        return;
    op->key_on = 0;
    op->state = RELEASE;
    op->changed = 1;
}

static void write_global(struct Ym *chip, int reg, int data)
{
    if (reg == 0x28) {                                    /* keys: channel in bits 0-2, one bit per operator above */
        int c = data & 3;
        if (c == 3)
            return;
        struct Channel *ch = &chip->channel[data & 4 ? c + 3 : c];
        if (data & 0xF0)
            ch->latch &= 0x7F;
        for (int o = 0; o < 4; o++) {
            if (data & 0x10 << o)
                key_on(ch, &ch->op[o]);
            else
                key_off(&ch->op[o]);
        }
    } else if (reg == 0x2B)
        chip->dac_on = data >> 7;
}

static void write_operator(struct Ym *chip, struct Channel *ch, int reg, int data)
{
    struct Operator *op = &ch->op[operator_order[reg >> 2 & 3]];

    switch (reg & 0xF0) {
    case 0x30:
        op->detune = data >> 4 & 7;
        op->multiple = data & 15;
        compute_step(chip, ch, op);
        return;
    case 0x40: op->total_level = data & 127; break;
    case 0x50:
        op->key_scale = data >> 6;
        op->attack = data & 31;
        break;
    case 0x60: op->decay = data & 31; break;
    case 0x70: op->sustain = data & 31; break;
    case 0x80:
        op->release = data & 15;
        op->sustain_level = data >> 4 == 15 ? 31 * 32 : (data >> 4) * 32;
        break;
    default: return;
    }
    op->changed = 1;
}

void ym_write(struct Ym *chip, int port, int reg, int data)
{
    data &= 255;
    if (reg < 0x30) {
        if (!port)
            write_global(chip, reg, data);
        return;
    }
    if ((reg & 3) == 3)
        return;
    struct Channel *ch = &chip->channel[(reg & 3) + port * 3];
    if (reg < 0xA0) {
        write_operator(chip, ch, reg, data);
        return;
    }
    switch (reg & 0xFC) {
    case 0xA0:                                            /* low bits of the frequency: now both parts count */
        ch->frequency = (ch->latch & 7) << 8 | data;
        ch->block = ch->latch >> 3 & 7;
        frequency_changed(chip, ch);
        break;
    case 0xA4: ch->latch = data & 0x3F; break;
    case 0xB0:
        ch->feedback = data >> 3 & 7;
        ch->algorithm = data & 7;
        ch->feedback_and_filter = ch->feedback;
        break;
    case 0xB4: ch->outputs = data & 0xC0; break;
    }
}

/* ---- envelopes ----------------------------------------------------------------------------------------------------- */

/* The envelope of one operator over a block.  In here the attenuation is a number with the sustain level in the top five
 * bits and 10 + 12 bits of attenuation below:  z = sustain level << 27 | attenuation << 12.
 *
 * Returns 1 when the operator is heard.  An operator that is not heard is not computed; only its phase goes on. */
struct Block {
    int samples;
    uint32_t first_tick, ticks;               /* of the envelope clock */
    uint32_t reciprocal;                      /* 2^33 / samples */
};

/* The attack comes nearer to 0 by a part of what is left, in the steps of the chip. */
static int attack_steps(int attenuation, int rate, const struct Block *block)
{
    if (rate >= 62)
        return 0;
    if (rate < 2)
        return attenuation;
    int shift = 11 - (rate >> 2), per_8_events = 4 + (rate & 3);
    if (shift < 0) {
        per_8_events <<= -shift;
        shift = 0;
    }
    uint32_t first = block->first_tick >> shift, events = ((block->first_tick + block->ticks) >> shift) - first;
    int sum = (first * per_8_events) & 7;
    while (events--) {
        sum += per_8_events;
        int steps = sum >> 3;
        sum &= 7;
        if (steps) {
            attenuation += (~attenuation * steps) >> 4;
            if (attenuation <= 0)
                return 0;
        }
    }
    return attenuation;
}

/* Sets the volume at the end of the block.  level: attenuation << 17 */
static void set_gain(struct Operator *op, uint32_t z, uint32_t level, int32_t start, const struct Block *block)
{
    uint32_t total = level + ((uint32_t)op->total_level << 20), shift = total >> 23 > 31 ? 31 : total >> 23;
    int32_t target = ym_gain[total >> 17 & 63] >> shift, difference = target - start;

    op->gain = start;
    op->gain_step = (int32_t)(((int64_t)(int32_t)block->reciprocal * difference) >> 32) - (difference >> 31);
    op->gain_target = target;
    uint32_t packed = ROTATE_RIGHT(z, 6);
    op->attenuation = packed;
    op->sustain_level = packed >> 16;
}

static void run_envelope(struct Channel *ch, struct Operator *op, const struct Block *block)
{
    int32_t start = op->gain_target;
    uint32_t z = ROTATE_RIGHT(op->attenuation | (uint32_t)op->sustain_level << 16, 26);

    if (op->changed) {
        int written = op->state == ATTACK ? op->attack : op->state == DECAY ? op->decay
                      : op->state == SUSTAIN ? op->sustain : op->release * 2 + 1;
        int rate = effective_rate(ch, op, written);
        if (op->state == ATTACK) {
            int attenuation = attack_steps((z << 5) >> 17, rate, block);
            if (!attenuation)
                op->state = DECAY;
            set_gain(op, (z & 0xF8000000) | attenuation << 12, (uint32_t)attenuation << 17, start, block);
            return;
        }
        uint32_t per_tick = rate < 2 ? 0 : ((4 + (rate & 3)) << (rate >> 2)) >> 2;
        op->rate = per_tick > 0x8000 ? 0x8000 : per_tick;
        op->dead = op->changed = 0;
    } else if (!op->rate) {                               /* the envelope stands still */
        op->gain = start;
        op->gain_step = 0;
        return;
    }

    uint32_t before = z;
    z = before + op->rate * block->ticks;
    uint32_t level = z << 5;
    if (op->state == DECAY && level >= z >> 5) {          /* the sustain level is reached: hold it exactly */
        op->state = SUSTAIN;
        op->changed = 1;
        uint32_t sustain_level = before >> 27;
        if ((before << 5) >> 22 <= sustain_level) {
            level = sustain_level << 22;
            z = sustain_level << 27 | sustain_level << 17;
        }
    }
    if (level >= 0x3F0u << 17) {                          /* as good as silent */
        op->dead = 1;
        z = (z & 0xF8000000) | 0x3FC000;
        level = 0x08000000;
    }
    set_gain(op, z, level, start, block);
}

static int operator_is_heard(struct Channel *ch, struct Operator *op, int threshold, const struct Block *block)
{
    if (op->dead && !op->changed)
        return 0;
    run_envelope(ch, op, block);
    if ((op->gain | op->gain_target) >= threshold)
        return 1;
    op->phase += op->step * block->samples;
    return 0;
}

/* ---- operators ----------------------------------------------------------------------------------------------------- */

static void put(int32_t *out, int32_t value, int how)
{
    if (how == ADD_TO_MIX)
        *out += value >> 8;
    else if (how == ADD)
        *out += value;
    else
        *out = value;
}

/* One operator over one block.  modulator: numbers that push the phase, or 0. */
static void run_operator(struct Channel *ch, struct Operator *op, const int32_t *modulator, int32_t *out, int how, int count)
{
    int32_t gain = op->gain;
    uint32_t phase = op->phase;
    int feedback = op == ch->op ? ch->feedback_and_filter & 255 : 0;
    const int16_t *wave = 0;                  /* 0 = the sine */

    if (feedback) {
        /* S1 pushes itself.  What comes out only depends on the depth, 16 steps per wave of the table. */
        int depth = 6 + (feedback << 6) - ((op->attenuation >> 6) + (op->total_level << 3));
        if (depth >= FEEDBACK_WAVES * 16) {               /* so deep that it is noise: compute the loop */
            int32_t last = ch->last, before_last = ch->before_last;
            for (int i = 0; i < count; i++) {
                int32_t now = ym_sine[(phase + ((uint32_t)(last + before_last) << (feedback - 3))) >> 23 << 1] * gain;
                phase += op->step;
                if (i & 1)
                    gain += op->gain_step;
                before_last = last;
                last = now;
                put(out + i, now, how);
            }
            ch->last = last;
            ch->before_last = before_last;
            op->phase = phase;
            return;
        }
        if (depth >= 0)
            wave = ym_feedback_wave[depth >> 4];
    }
    for (int i = 0; i < count; i++) {
        uint32_t place = (phase + (modulator ? (uint32_t)modulator[i] << 6 : 0)) >> 23;
        put(out + i, (wave ? wave[place] : ym_sine[place << 1]) * gain, how);
        phase += op->step;
        if (i & 1)
            gain += op->gain_step;
    }
    op->phase = phase;
}

/* ---- a channel ------------------------------------------------------------------------------------------------------ */

/* Three instruments of the games have overtones far above what the output can hold; they come back as wrong low notes.  Their
 * treble is taken down.  Recognized by algorithm, feedback and the multiple of S1. */
enum { NO_FILTER, HALF_TREBLE, THREE_QUARTER_TREBLE };

static int filter_of(const struct Channel *ch, int *route)
{
    int instrument = ch->algorithm | ch->feedback << 8 | ch->op[0].multiple << 16;

    *route = ch->algorithm;
    if (instrument == 0xF0704) {
        *route = 8;
        return HALF_TREBLE;
    }
    if (instrument == 0x20701 || instrument == 0x10601) {
        *route = 9;
        return instrument == 0x20701 ? HALF_TREBLE : THREE_QUARTER_TREBLE;
    }
    return NO_FILTER;
}

/* Does anything reach the output?  heard: one bit per operator */
static int reaches_output(int route, int heard)
{
    int empty = 0, any = 0;

    for (int k = 0; k < 4; k++) {
        const struct Route *r = &routes[route][k];
        if (!(heard >> k & 1)) {
            if (r->how == WRITE)
                empty |= r->target;
        } else if (r->target == MIX)
            any = 1;
        else
            empty &= ~r->target;
    }
    return route > 7 ? !(empty & A) : any;
}

static void render_channel(struct Channel *ch, int32_t *mix, const struct Block *block)
{
    int32_t buffer[4][64];                    /* A and B are used */
    int heard = 0, count = block->samples, route, filter;

    if (ch->latch & 0x80)
        return;
    for (int k = 0; k < 4; k++) {
        int threshold = carriers[ch->algorithm] >> k & 1 ? HEARD_AS_CARRIER : HEARD_AS_MODULATOR;
        heard |= operator_is_heard(ch, &ch->op[k], threshold, block) << k;
    }
    filter = filter_of(ch, &route);

    if (!reaches_output(route, heard) || !ch->outputs) {
        for (int k = 0; k < 4; k++)
            if (heard >> k & 1)
                ch->op[k].phase += ch->op[k].step * count;
        if (!heard) {
            int dead = 0;
            for (int k = 0; k < 4; k++)
                dead += ch->op[k].dead && !ch->op[k].changed;
            if (dead == 4)
                ch->latch |= 0x80;
        }
        return;
    }

    int empty = 0;                                        /* buffers without contents, one bit each */
    for (int k = 0; k < 4; k++) {
        const struct Route *r = &routes[route][k];
        int how = r->how;
        if (!(heard >> k & 1)) {
            if (how == WRITE)
                empty |= r->target;
            continue;
        }
        if (how == ADD && (empty & r->target))
            how = WRITE;
        run_operator(ch, &ch->op[k], r->source && !(empty & r->source) ? buffer[r->source] : 0,
                     r->target == MIX ? mix : buffer[r->target], how, count);
        if (how == WRITE)
            empty &= ~r->target;
    }

    if (filter) {
        int32_t low = ch->feedback_and_filter & ~255;
        for (int i = 0; i < count; i++) {
            int32_t high = buffer[A][i] - low;
            mix[i] += (filter == HALF_TREBLE ? low + (high >> 1) : low + high - (high >> 2)) >> 8;
            low += high >> 2;
        }
        ch->feedback_and_filter = (low & ~255) | (ch->feedback_and_filter & 255);
    }
}

/* ---- blocks and slots ------------------------------------------------------------------------------------------------ */

void ym_render(struct Ym *chip, int32_t *mix, int count)
{
    struct Block block = { count, chip->envelope_ticks, 0,
                           count == 4 ? 0x7FFFFFFF : (uint32_t)((0x200000000ull + count - 1) / count) };

    chip->envelope_fraction += (chip->envelope_step * count) >> 6;
    block.ticks = chip->envelope_fraction >> 16;
    chip->envelope_fraction &= 0xFFFF;
    chip->envelope_ticks += block.ticks;
    for (int c = 0; c < 6; c++)
        render_channel(&chip->channel[c], mix, &block);
}

static int is_key_on(uint32_t event)
{
    return (event >> 8 & 0x3FF) == 0x28 && (event & 0xF0);
}

static void apply(struct Ym *chip, uint32_t event)
{
    int port = event >> 16 & 3;

    if (port < 2)                                         /* 2 and 3 are for other chips */
        ym_write(chip, port, event >> 8 & 255, event & 255);
}

#define SLOT 228                              /* samples per picture; 262 lines */
#define SAMPLE_OF_LINE(line) (((unsigned)(line) * 56601 >> 16) & ~3u)

/* Blocks of up to 64 samples.  A key-on ends a block before it, and a block of 16 samples follows, so that short attacks are
 * drawn well. */
void ym_slot(struct Ym *chip, const uint16_t *times, const uint32_t *events, int count, int shift, int32_t *mix)
{
    unsigned position = 0;
    int next = 0;

    while (position < SLOT) {
        unsigned end = position + 64 > SLOT ? SLOT : position + 64, last = ~0u;
        int i, same_time = next;              /* first event with the time of event i */
        for (i = next; i < count; i++) {
            unsigned at = SAMPLE_OF_LINE((unsigned)times[i] << shift);
            if (at != last) {
                last = at;
                same_time = i;
            }
            if (at >= end)
                break;
            if (is_key_on(events[i])) {
                if (at > position) {
                    end = at;
                    i = same_time;
                    break;
                }
                end = position + 16 > SLOT ? SLOT : position + 16;
            }
        }
        for (; next < i; next++)
            apply(chip, events[next]);
        ym_render(chip, mix + position, end - position);
        position = end;
    }
    for (; next < count; next++)
        apply(chip, events[next]);
}
