/* ym2612.c - the FM sound chip YM2612, sample by sample as the chip computes it.
 *
 * Six channels with four operators each.  An operator is a sine wave with an envelope.  Some of them push the phase of others to and
 * fro, which makes the sound rich; the others are heard.  Which one does what is the "algorithm" of the channel.
 *
 * Volumes are logarithmic inside the chip: attenuations are added, a table turns them into numbers at the end.
 *
 * Everything is written down twice.  ym2612_sample() reads the registers anew for every sample; that is simple, and there is nothing
 * that could be out of date.  ym2612_run() computes many samples between two writes, one channel after the other, with what stays the
 * same meanwhile taken out of the loop.  Both give the same numbers (test/fm_chip.c compares them).
 *
 * Left out: the mode CSM, in which a timer presses the keys of channel 3, and the coarse steps of the chip's output (9 bits). */
#include <math.h>
#include <string.h>
#include "ym2612.h"

/* The four operators in the order of the registers.  The chip computes them in this order, too. */
enum { S1, S3, S2, S4 };

enum State { ATTACK, DECAY, SUSTAIN, RELEASE };
enum { SILENT = 1023, HALF = 512 };

/* registers that all channels share */
enum { VIBRATO = 0x22, MODE = 0x27, KEYS = 0x28, SPEECH = 0x2A, SPEECH_ON = 0x2B };

/* registers of an operator, for S1 of channel 1; + 4 for the next operator, + 1 for the next channel */
enum { DETUNE_MULTIPLE = 0x30, TOTAL_LEVEL = 0x40, KEY_SCALE_ATTACK = 0x50, TREMOLO_DECAY = 0x60, SUSTAIN_RATE = 0x70, LEVEL_RELEASE = 0x80,
       TURNS = 0x90 };

/* registers of a channel */
enum { FREQUENCY = 0xA0, FREQUENCY_HIGH = 0xA4, OWN_FREQUENCY = 0xA8, OWN_FREQUENCY_HIGH = 0xAC, FEEDBACK_ALGORITHM = 0xB0, OUTPUTS = 0xB4 };

static int channel_reg(const struct Ym2612 *chip, int channel, int reg)
{
    return chip->reg[channel / 3][reg + channel % 3];
}

static int operator_reg(const struct Ym2612 *chip, int channel, int op, int reg)
{
    return chip->reg[channel / 3][reg + op * 4 + channel % 3];
}

/* ---- pitch ---------------------------------------------------------------------------------------------------------------------- */

static int frequency_of(const struct Ym2612 *chip, int channel, int op)
{
    static const uint8_t own[4] = { [S1] = 1, [S3] = 0, [S2] = 2 };

    if (channel == 2 && op != S4 && (chip->reg[0][MODE] & 0xC0))
        return chip->own_frequency[own[op]];
    return chip->frequency[channel];
}

/* The octave and the highest bits of the note: 0 to 31. */
static int key_code(int frequency)
{
    int octave = frequency >> 11, top = frequency >> 7 & 15;

    return octave << 2 | (top > 8 ? 3 : top == 8 ? 2 : top == 7);
}

/* The slow oscillator moves the note a little.  How much: eight steps for a quarter of its wave, eight depths; bit 0, 1 and 2 stand
 * for a quarter, a half and the whole of the note's upper seven bits. */
static int with_vibrato(const struct Ym2612 *chip, int note, int depth)
{
    static const uint8_t amount[8][8] = {
        { 0 }, { 0, 0, 0, 0, 1, 1, 1, 1 }, { 0, 0, 0, 1, 1, 1, 2, 2 }, { 0, 0, 1, 1, 2, 2, 3, 3 }, { 0, 0, 1, 2, 2, 2, 3, 4 },
        { 0, 0, 2, 3, 4, 4, 5, 6 }, { 0, 0, 2, 3, 4, 4, 5, 6 }, { 0, 0, 2, 3, 4, 4, 5, 6 },
    };
    int step = chip->vibrato_step >> 2, high = note >> 4, change = 0, parts;

    parts = amount[depth][step & 8 ? ~step & 7 : step & 7];
    for (int i = 0; i < 3; i++)
        if (parts >> i & 1)
            change += high >> (2 - i);
    change = (depth > 5 ? change << (depth - 5) : change) >> 2;
    return (note * 2 + (step & 16 ? -change : change)) & 0xFFF;           /* one more bit than before */
}

/* By how much the phase grows in every sample. */
static uint32_t phase_step(const struct Ym2612 *chip, int channel, int op)
{
    static const uint8_t detune[4][32] = {
        { 0 },
        { 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 6, 6, 7, 8, 8, 8, 8 },
        { 1, 1, 1, 1, 2, 2, 2, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 6, 6, 7, 8, 8, 9, 10, 11, 12, 13, 14, 16, 16, 16, 16 },
        { 2, 2, 2, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 6, 6, 7, 8, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 20, 22, 22, 22, 22 },
    };
    int frequency = frequency_of(chip, channel, op), setting = operator_reg(chip, channel, op, DETUNE_MULTIPLE), multiple = setting & 15;
    int note = with_vibrato(chip, frequency & 0x7FF, channel_reg(chip, channel, OUTPUTS) & 7);
    int shift = detune[setting >> 4 & 3][key_code(frequency)];
    uint32_t step = (uint32_t)note << (frequency >> 11) >> 2;

    step = (setting & 0x40 ? step - shift : step + shift) & 0x1FFFF;
    return multiple ? step * multiple : step / 2;
}

/* ---- envelope ------------------------------------------------------------------------------------------------------------------------ */

/* The speed of the envelope in its present state: 0 to 63.  High notes are faster. */
static int envelope_rate(const struct Ym2612 *chip, int channel, int op)
{
    int scale = operator_reg(chip, channel, op, KEY_SCALE_ATTACK), rate;

    switch (chip->op[channel][op].state) {
    case ATTACK:
        rate = scale & 31;
        break;
    case DECAY:
        rate = operator_reg(chip, channel, op, TREMOLO_DECAY) & 31;
        break;
    case SUSTAIN:
        rate = operator_reg(chip, channel, op, SUSTAIN_RATE) & 31;
        break;
    default:
        rate = (operator_reg(chip, channel, op, LEVEL_RELEASE) & 15) * 2 + 1;
    }
    if (!rate)
        return 0;
    rate = rate * 2 + (key_code(frequency_of(chip, channel, op)) >> (3 - (scale >> 6)));
    return rate > 63 ? 63 : rate;
}

/* How far the envelope moves now.  Slow ones move only from time to time; four rates lie between two powers of two, and the tables
 * say in which of eight steps they are faster. */
static int envelope_step(int rate, uint32_t time)
{
    static const uint8_t slow[4] = { 0xAA, 0xBA, 0xEE, 0xFE }, fast[4] = { 0x00, 0x88, 0xAA, 0xEE };
    int shift = rate < 48 ? 11 - rate / 4 : 0, quarter = rate < 4 ? 0 : rate & 3;

    if (rate < 2 || (time & ((1u << shift) - 1)))
        return 0;
    if (rate >= 60)
        return 8;
    if (rate < 48)
        return slow[quarter] >> (time >> shift & 7) & 1;
    return 1 << (rate / 4 - 12) << (fast[quarter] >> (time & 7) & 1);
}

static int sustain_level(const struct Ym2612 *chip, int channel, int op)
{
    int level = operator_reg(chip, channel, op, LEVEL_RELEASE) >> 4;

    return (level == 15 ? 31 : level) * 32;
}

/* From the attack to the next state, if the tone is loud already. */
static void end_attack(struct Ym2612 *chip, int channel, int op)
{
    if (chip->op[channel][op].attenuation == 0)
        chip->op[channel][op].state = sustain_level(chip, channel, op) ? DECAY : SUSTAIN;
}

enum { AT_ONCE = 62 };                         /* such a fast attack does not need any time */

static void begin_attack(struct Ym2612 *chip, int channel, int op)
{
    struct Ym2612Operator *o = &chip->op[channel][op];

    o->state = ATTACK;
    if (envelope_rate(chip, channel, op) >= AT_ONCE)
        o->attenuation = 0;
    end_attack(chip, channel, op);
}

/* Envelopes of the PSG: with bit 3 of register 90 the envelope is repeated, as in an older chip.  When it has come down to the
 * middle, it begins again, or with HOLDS stays there.  With ALTERNATES it is turned upside down each time. */
enum { REPEATS = 8, BEGINS_TURNED = 4, ALTERNATES = 2, HOLDS = 1 };

static int is_upside_down(const struct Ym2612 *chip, int channel, int op)
{
    const struct Ym2612Operator *o = &chip->op[channel][op];
    int kind = operator_reg(chip, channel, op, TURNS);

    return (kind & REPEATS) && o->state != RELEASE && o->turned != ((kind & BEGINS_TURNED) != 0);
}

static void repeat_envelope(struct Ym2612 *chip, int channel, int op)
{
    struct Ym2612Operator *o = &chip->op[channel][op];
    int kind = operator_reg(chip, channel, op, TURNS);

    if (!(kind & REPEATS) || o->attenuation < HALF || o->state == RELEASE)
        return;
    if (kind & HOLDS) {
        if (kind & ALTERNATES)
            o->turned = 1;
        if (o->state != ATTACK && !is_upside_down(chip, channel, op))
            o->attenuation = SILENT;
        return;
    }
    if (kind & ALTERNATES)
        o->turned ^= 1;
    else
        o->phase = 0;
    if (o->state != ATTACK)
        begin_attack(chip, channel, op);
}

static void step_envelope(struct Ym2612 *chip, int channel, int op)
{
    struct Ym2612Operator *o = &chip->op[channel][op];
    int rate, step, attenuation = o->attenuation;

    if (o->state == DECAY && attenuation >= sustain_level(chip, channel, op))
        o->state = SUSTAIN;
    rate = envelope_rate(chip, channel, op);
    step = envelope_step(rate, chip->envelope_time);
    if (!step || (o->state == ATTACK && rate >= AT_ONCE))             /* if an attack becomes so fast later, it stands still */
        return;
    if (o->state == ATTACK) {
        o->attenuation = attenuation + ((~attenuation * step) >> 4);
        end_attack(chip, channel, op);
        return;
    }
    if (!(operator_reg(chip, channel, op, TURNS) & REPEATS))
        attenuation += step;
    else if (attenuation < HALF)                          /* four times as fast, down to the middle */
        attenuation += 4 * step;
    if (o->state == RELEASE && (operator_reg(chip, channel, op, TURNS) & REPEATS) && attenuation >= HALF)
        attenuation = SILENT;
    o->attenuation = attenuation > SILENT ? SILENT : attenuation;
}

static void press_key(struct Ym2612 *chip, int channel, int op)
{
    struct Ym2612Operator *o = &chip->op[channel][op];

    if (o->key)
        return;
    o->key = 1;
    o->phase = 0;
    o->turned = 0;
    begin_attack(chip, channel, op);
}

static void release_key(struct Ym2612 *chip, int channel, int op)
{
    struct Ym2612Operator *o = &chip->op[channel][op];

    if (!o->key)
        return;
    o->key = 0;
    if (is_upside_down(chip, channel, op))
        o->attenuation = (HALF - o->attenuation) & SILENT;
    if ((operator_reg(chip, channel, op, TURNS) & REPEATS) && o->attenuation >= HALF)
        o->attenuation = SILENT;
    o->state = RELEASE;
}

/* ---- one operator ------------------------------------------------------------------------------------------------------------------------- */

static uint16_t log_sine[256], power[256];    /* a quarter of a wave as attenuations; 2^(i/256) without the 1, 10 bits */

static void make_tables(void)
{
    const double pi = 3.14159265358979323846;

    for (int i = 0; i < 256; i++) {
        log_sine[i] = lround(-log2(sin((2 * i + 1) * pi / 1024)) * 256);
        power[i] = lround((pow(2, i / 256.0) - 1) * 1024);
    }
}

/* All that makes an operator quieter: envelope, its own volume, tremolo. */
static int attenuation_of(const struct Ym2612 *chip, int channel, int op)
{
    static const uint8_t tremolo_shift[4] = { 8, 3, 1, 0 };
    int attenuation = chip->op[channel][op].attenuation;

    if (is_upside_down(chip, channel, op))
        attenuation = (HALF - attenuation) & SILENT;
    attenuation += (operator_reg(chip, channel, op, TOTAL_LEVEL) & 127) * 8;
    if (operator_reg(chip, channel, op, TREMOLO_DECAY) & 0x80) {
        int step = chip->vibrato_step, tremolo = (step < 64 ? 63 - step : step - 64) * 2;
        attenuation += tremolo >> tremolo_shift[channel_reg(chip, channel, OUTPUTS) >> 4 & 3];
    }
    return attenuation > SILENT ? SILENT : attenuation;
}

/* push: how far another operator pushes the phase, 1024 = a whole wave */
static int output_of(const struct Ym2612 *chip, int channel, int op, int push)
{
    int place = (int)(chip->op[channel][op].phase >> 10) + push;
    int loss = log_sine[place & 256 ? ~place & 255 : place & 255] + attenuation_of(chip, channel, op) * 4;
    int value = ((power[~loss & 255] | 1024) << 2) >> (loss >> 8);

    return place & 512 ? -value : value;
}

/* ---- one channel ---------------------------------------------------------------------------------------------------------------------------- */

/* The first operator pushes itself with its last two outputs.  S2 is computed after S3; where it pushes S3, that happens in the next
 * sample. */
static int channel_output(struct Ym2612 *chip, int channel)
{
    int setting = channel_reg(chip, channel, FEEDBACK_ALGORITHM), feedback = setting >> 3 & 7;
    int16_t *first = chip->first[channel], *delayed = &chip->delayed[channel];
    int push = feedback ? (first[0] + first[1]) >> (10 - feedback) : 0, s1 = output_of(chip, channel, S1, push), s2, s3, sum;

#define S(number, pushed_by) output_of(chip, channel, number, (pushed_by) >> 1)
    first[1] = first[0];
    first[0] = s1;
    switch (setting & 7) {
    case 0:                                               /* S1 > S2 > S3 > S4 */
        s3 = S(S3, *delayed);
        s2 = S(S2, s1);
        *delayed = s2;
        sum = S(S4, s3);
        break;
    case 1:                                               /* S1 + S2 > S3 > S4 */
        s3 = S(S3, *delayed);
        s2 = S(S2, 0);
        *delayed = s1 + s2;
        sum = S(S4, s3);
        break;
    case 2:                                               /* S1 + (S2 > S3) > S4 */
        s3 = S(S3, *delayed);
        s2 = S(S2, 0);
        *delayed = s2;
        sum = S(S4, s1 + s3);
        break;
    case 3:                                               /* (S1 > S2) + S3 > S4 */
        s3 = S(S3, 0);
        s2 = S(S2, s1);
        sum = S(S4, *delayed + s3);
        *delayed = s2;
        break;
    case 4:                                               /* S1 > S2, S3 > S4 */
        s3 = S(S3, 0);
        sum = S(S2, s1) + S(S4, s3);
        break;
    case 5:                                               /* S1 > S2, S3 and S4 */
        s3 = S(S3, *delayed);
        *delayed = s1;
        sum = s3 + S(S2, s1) + S(S4, s1);
        break;
    case 6:                                               /* S1 > S2, S3, S4 */
        sum = S(S3, 0) + S(S2, s1) + S(S4, 0);
        break;
    default:                                              /* four voices */
        sum = s1 + S(S3, 0) + S(S2, 0) + S(S4, 0);
    }
#undef S
    return sum > YM2612_LOUDEST ? YM2612_LOUDEST : sum < -YM2612_LOUDEST - 1 ? -YM2612_LOUDEST - 1 : sum;
}

/* ---- the chip --------------------------------------------------------------------------------------------------------------------------------- */

static void step_time(struct Ym2612 *chip)
{
    static const uint8_t samples_per_step[8] = { 108, 77, 71, 67, 62, 44, 8, 5 };
    int setting = chip->reg[0][VIBRATO], envelopes_move = ++chip->thirds == 3;

    for (int channel = 0; channel < 6; channel++)
        for (int op = 0; op < 4; op++) {
            struct Ym2612Operator *o = &chip->op[channel][op];
            o->phase = (o->phase + phase_step(chip, channel, op)) & 0xFFFFF;
        }
    if (!(setting & 8))
        chip->vibrato_time = chip->vibrato_step = 0;
    else if (++chip->vibrato_time >= samples_per_step[setting & 7]) {
        chip->vibrato_time = 0;
        chip->vibrato_step = (chip->vibrato_step + 1) & 127;
    }
    if (!envelopes_move)
        return;
    chip->thirds = 0;
    chip->envelope_time = chip->envelope_time == 4095 ? 1 : chip->envelope_time + 1;
    for (int channel = 0; channel < 6; channel++)
        for (int op = 0; op < 4; op++)
            step_envelope(chip, channel, op);
}

void ym2612_sample(struct Ym2612 *chip, int out[2])
{
    out[0] = out[1] = 0;
    for (int channel = 0; channel < 6; channel++) {
        for (int op = 0; op < 4; op++)
            repeat_envelope(chip, channel, op);
        int level = channel_output(chip, channel), outputs = channel_reg(chip, channel, OUTPUTS);
        if (channel == 5 && (chip->reg[0][SPEECH_ON] & 0x80))
            level = (chip->reg[0][SPEECH] - 128) * 64;
        if (outputs & 0x80)
            out[0] += level;
        if (outputs & 0x40)
            out[1] += level;
    }
    step_time(chip);
}

/* ---- many samples at once ------------------------------------------------------------------------------------------------------------------ */

enum { AT_MOST = 64 };                        /* samples of one piece */

/* What stays the same for an operator while no register is written and the slow oscillator stands still. */
struct Constant {
    uint32_t step;                            /* of the phase */
    int quieter;                              /* its own volume and tremolo, added to the envelope */
    int rate;                                 /* of the envelope in its present state */
};

static void read_operator(const struct Ym2612 *chip, int channel, int op, struct Constant *c)
{
    static const uint8_t tremolo_shift[4] = { 8, 3, 1, 0 };

    c->step = phase_step(chip, channel, op);
    c->quieter = (operator_reg(chip, channel, op, TOTAL_LEVEL) & 127) * 8;
    if (operator_reg(chip, channel, op, TREMOLO_DECAY) & 0x80) {
        int step = chip->vibrato_step, tremolo = (step < 64 ? 63 - step : step - 64) * 2;
        c->quieter += tremolo >> tremolo_shift[channel_reg(chip, channel, OUTPUTS) >> 4 & 3];
    }
    c->rate = envelope_rate(chip, channel, op);
}

/* The same as output_of() for an envelope that is not repeated. */
static inline int quick_output(const struct Ym2612Operator *o, const struct Constant *c, int push)
{
    int attenuation = o->attenuation + c->quieter, place, loss, value;

    if (attenuation >= 13 * 64)                           /* 13 times halved nothing is left */
        return 0;
    place = (int)(o->phase >> 10) + push;
    loss = log_sine[place & 256 ? ~place & 255 : place & 255] + attenuation * 4;
    value = ((power[~loss & 255] | 1024) << 2) >> (loss >> 8);
    return place & 512 ? -value : value;
}

static uint32_t next_envelope_time(uint32_t time)
{
    return time == 4095 ? 1 : time + 1;
}

/* One channel; out: its level for each sample.  The shared clocks are the caller's, here is a copy of them. */
static void run_channel(struct Ym2612 *chip, int channel, int16_t *out, int samples)
{
    struct Ym2612Operator *o = chip->op[channel];
    int16_t *first = chip->first[channel], *delayed = &chip->delayed[channel];
    int setting = channel_reg(chip, channel, FEEDBACK_ALGORITHM), feedback = setting >> 3 & 7, repeats = 0, rests = 1;
    uint32_t time = chip->envelope_time;
    int thirds = chip->thirds;
    struct Constant c[4];

    for (int op = 0; op < 4; op++) {
        read_operator(chip, channel, op, &c[op]);
        repeats |= operator_reg(chip, channel, op, TURNS) & REPEATS;
        rests &= o[op].state == RELEASE && o[op].attenuation == SILENT;
    }
    if (!repeats && rests && !(first[0] | first[1] | *delayed)) {     /* a channel that rests: only the phases go on */
        for (int op = 0; op < 4; op++)
            o[op].phase = (o[op].phase + c[op].step * samples) & 0xFFFFF;
        memset(out, 0, samples * sizeof *out);
        return;
    }

#define S(number, pushed_by) quick_output(&o[number], &c[number], (pushed_by) >> 1)
    for (int i = 0; i < samples; i++) {
        int s1, s2, s3, sum;

        if (repeats) {
            for (int op = 0; op < 4; op++)
                repeat_envelope(chip, channel, op);
            sum = channel_output(chip, channel);
        } else {
            s1 = quick_output(&o[S1], &c[S1], feedback ? (first[0] + first[1]) >> (10 - feedback) : 0);
            first[1] = first[0];
            first[0] = s1;
            switch (setting & 7) {                        /* as in channel_output() */
            case 0:
                s3 = S(S3, *delayed);
                s2 = S(S2, s1);
                *delayed = s2;
                sum = S(S4, s3);
                break;
            case 1:
                s3 = S(S3, *delayed);
                s2 = S(S2, 0);
                *delayed = s1 + s2;
                sum = S(S4, s3);
                break;
            case 2:
                s3 = S(S3, *delayed);
                s2 = S(S2, 0);
                *delayed = s2;
                sum = S(S4, s1 + s3);
                break;
            case 3:
                s3 = S(S3, 0);
                s2 = S(S2, s1);
                sum = S(S4, *delayed + s3);
                *delayed = s2;
                break;
            case 4:
                s3 = S(S3, 0);
                sum = S(S2, s1) + S(S4, s3);
                break;
            case 5:
                s3 = S(S3, *delayed);
                *delayed = s1;
                sum = s3 + S(S2, s1) + S(S4, s1);
                break;
            case 6:
                sum = S(S3, 0) + S(S2, s1) + S(S4, 0);
                break;
            default:
                sum = s1 + S(S3, 0) + S(S2, 0) + S(S4, 0);
            }
            sum = sum > YM2612_LOUDEST ? YM2612_LOUDEST : sum < -YM2612_LOUDEST - 1 ? -YM2612_LOUDEST - 1 : sum;
        }
        out[i] = sum;
        for (int op = 0; op < 4; op++)
            o[op].phase = (o[op].phase + c[op].step) & 0xFFFFF;
        if (++thirds < 3)
            continue;
        thirds = 0;
        time = next_envelope_time(time);
        for (int op = 0; op < 4; op++) {
            int state = o[op].state;
            if (state != DECAY && !envelope_step(c[op].rate, time) && !repeats)
                continue;                                 /* nothing moves; in DECAY the next state can come without a step */
            chip->envelope_time = time;                   /* step_envelope() looks at it */
            step_envelope(chip, channel, op);
            if (o[op].state != state)
                c[op].rate = envelope_rate(chip, channel, op);
        }
    }
#undef S
}

/* out: left and right for each sample */
void ym2612_run(struct Ym2612 *chip, int (*out)[2], int samples)
{
    static const uint8_t samples_per_step[8] = { 108, 77, 71, 67, 62, 44, 8, 5 };
    int setting = chip->reg[0][VIBRATO];

    memset(out, 0, samples * sizeof *out);
    while (samples > 0) {
        int16_t level[AT_MOST];
        int now = samples < AT_MOST ? samples : AT_MOST;
        uint32_t time = chip->envelope_time;

        if (!(setting & 8) && chip->vibrato_step)
            now = 1;                                      /* it stops after the next sample */
        else if (setting & 8) {
            int left = samples_per_step[setting & 7] - chip->vibrato_time;
            now = left < 1 ? 1 : left < now ? left : now;
        }
        for (int channel = 0; channel < 6; channel++) {
            int outputs = channel_reg(chip, channel, OUTPUTS);

            chip->envelope_time = time;
            run_channel(chip, channel, level, now);
            if (channel == 5 && (chip->reg[0][SPEECH_ON] & 0x80))
                for (int i = 0; i < now; i++)
                    level[i] = (chip->reg[0][SPEECH] - 128) * 64;
            if (outputs & 0x80)
                for (int i = 0; i < now; i++)
                    out[i][0] += level[i];
            if (outputs & 0x40)
                for (int i = 0; i < now; i++)
                    out[i][1] += level[i];
        }
        chip->envelope_time = time;
        for (int i = 0; i < now; i++)
            if (++chip->thirds == 3) {
                chip->thirds = 0;
                chip->envelope_time = next_envelope_time(chip->envelope_time);
            }
        if (!(setting & 8)) {
            chip->vibrato_time = chip->vibrato_step = 0;
        } else {
            chip->vibrato_time += now;
            if (chip->vibrato_time >= samples_per_step[setting & 7]) {
                chip->vibrato_time = 0;
                chip->vibrato_step = (chip->vibrato_step + 1) & 127;
            }
        }
        samples -= now;
        out += now;
    }
}

static void write_keys(struct Ym2612 *chip, int value)
{
    static const uint8_t bit[4] = { [S1] = 0x10, [S2] = 0x20, [S3] = 0x40, [S4] = 0x80 };
    int channel = (value & 3) + (value & 4 ? 3 : 0);

    if ((value & 3) == 3)
        return;
    for (int op = 0; op < 4; op++)
        if (value & bit[op])
            press_key(chip, channel, op);
        else
            release_key(chip, channel, op);
}

void ym2612_write(struct Ym2612 *chip, int half, int reg, uint8_t value)
{
    if (reg < DETUNE_MULTIPLE ? half : (reg & 3) == 3)
        return;                                           /* there is no such register */
    chip->reg[half][reg] = value;
    if (reg == KEYS)
        write_keys(chip, value);
    else if (reg >= FREQUENCY && reg < FREQUENCY + 3)
        chip->frequency[half * 3 + reg - FREQUENCY] = (chip->high & 0x3F) << 8 | value;
    else if (reg >= FREQUENCY_HIGH && reg < FREQUENCY_HIGH + 3)
        chip->high = value;
    else if (reg >= OWN_FREQUENCY && reg < OWN_FREQUENCY + 3 && !half)
        chip->own_frequency[reg - OWN_FREQUENCY] = (chip->own_high & 0x3F) << 8 | value;
    else if (reg >= OWN_FREQUENCY_HIGH && reg < OWN_FREQUENCY_HIGH + 3 && !half)
        chip->own_high = value;
}

void ym2612_reset(struct Ym2612 *chip)
{
    make_tables();
    memset(chip, 0, sizeof *chip);
    for (int channel = 0; channel < 6; channel++) {
        chip->reg[channel / 3][OUTPUTS + channel % 3] = 0xC0;
        for (int op = 0; op < 4; op++) {
            chip->op[channel][op].state = RELEASE;
            chip->op[channel][op].attenuation = SILENT;
        }
    }
}
