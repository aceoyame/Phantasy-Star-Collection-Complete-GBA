/* ym2413.c - the FM sound chip YM2413 (OPLL), sample by sample as the chip computes it.
 *
 * Nine channels with two operators each: the first one, the modulator, pushes the phase of the second one, the carrier, to and
 * fro, and only the carrier is heard.  The sound of a channel is one of fifteen instruments that are built into the chip, or one
 * that the program describes in registers 0-7.  In rhythm mode the last six operators play five drums instead.
 *
 * Volumes are logarithmic inside the chip: attenuations are added, a table turns them into numbers at the end.
 *
 * As in ym2612.c everything is written down twice: opll_sample() reads the registers anew for every sample, opll_run() computes many
 * samples between two writes with the same result (test/fm_chip_runs.c). */
#include <math.h>
#include <string.h>
#include "ym2413.h"

enum State { DAMP, ATTACK, DECAY, SUSTAIN, RELEASE };     /* DAMP: the old tone dies quickly before a new one begins */
enum { SILENT = 127, NEARLY_SILENT = 123, WAVE = 1024, PHASE_BITS = 19, PHASE_FRACTION = 9 };

/* registers */
enum { RHYTHM = 0x0E, FREQUENCY = 0x10, KEY = 0x20, VOLUME = 0x30 };
enum { RHYTHM_ON = 0x20, KEY_ON = 0x10, KEEP_SOUNDING = 0x20 };

/* the operators of the drums; the bass drum has two, as an ordinary channel */
enum { BASS_DRUM = 12, HIGH_HAT = 14, SNARE_DRUM = 15, TOM = 16, CYMBAL = 17 };

/* ---- instruments: eight bytes as in registers 0 to 7 ------------------------------------------------------------------ */

static const uint8_t instruments[19][8] = {
    { 0 },                                                /* 0: the program's own */
    { 0x71, 0x61, 0x1E, 0x17, 0xD0, 0x78, 0x00, 0x17 },   /* violin */
    { 0x13, 0x41, 0x1A, 0x0D, 0xD8, 0xF7, 0x23, 0x13 },   /* guitar */
    { 0x13, 0x01, 0x99, 0x00, 0xF2, 0xC4, 0x21, 0x23 },   /* piano */
    { 0x11, 0x61, 0x0E, 0x07, 0x8D, 0x64, 0x70, 0x27 },   /* flute */
    { 0x32, 0x21, 0x1E, 0x06, 0xE1, 0x76, 0x01, 0x28 },   /* clarinet */
    { 0x31, 0x22, 0x16, 0x05, 0xE0, 0x71, 0x00, 0x18 },   /* oboe */
    { 0x21, 0x61, 0x1D, 0x07, 0x82, 0x81, 0x11, 0x07 },   /* trumpet */
    { 0x33, 0x21, 0x2D, 0x13, 0xB0, 0x70, 0x00, 0x07 },   /* organ */
    { 0x61, 0x61, 0x1B, 0x06, 0x64, 0x65, 0x10, 0x17 },   /* horn */
    { 0x41, 0x61, 0x0B, 0x18, 0x85, 0xF0, 0x81, 0x07 },   /* synthesizer */
    { 0x33, 0x01, 0x83, 0x11, 0xEA, 0xEF, 0x10, 0x04 },   /* harpsichord */
    { 0x17, 0xC1, 0x24, 0x07, 0xF8, 0xF8, 0x22, 0x12 },   /* vibraphone */
    { 0x61, 0x50, 0x0C, 0x05, 0xD2, 0xF5, 0x40, 0x42 },   /* synthesizer bass */
    { 0x01, 0x01, 0x55, 0x03, 0xE9, 0x90, 0x03, 0x02 },   /* acoustic bass */
    { 0x41, 0x41, 0x89, 0x03, 0xF1, 0xE4, 0xC0, 0x13 },   /* electric guitar */
    { 0x01, 0x01, 0x18, 0x0F, 0xDF, 0xF8, 0x6A, 0x6D },   /* bass drum */
    { 0x01, 0x01, 0x00, 0x00, 0xC8, 0xD8, 0xA7, 0x68 },   /* high hat and snare drum */
    { 0x05, 0x01, 0x00, 0x00, 0xF8, 0xAA, 0x59, 0x55 },   /* tom and cymbal */
};
enum { FIRST_DRUMS = 16 };

static int rhythm_mode(const struct Opll *chip)
{
    return chip->reg[RHYTHM] & RHYTHM_ON;
}

static int is_carrier(int number)
{
    return number & 1;
}

/* the drums that consist of one operator each */
static int is_single_drum(const struct Opll *chip, int number)
{
    return number >= HIGH_HAT && rhythm_mode(chip);
}

static const uint8_t *instrument_of(const struct Opll *chip, int channel)
{
    int number = chip->reg[VOLUME + channel] >> 4;

    if (channel >= 6 && rhythm_mode(chip))
        return instruments[FIRST_DRUMS + channel - 6];
    return number ? instruments[number] : chip->reg;
}

/* bits of the first two bytes */
enum { TREMOLO = 0x80, VIBRATO = 0x40, HOLDS = 0x20 /* the tone stays at the sustain level */, FASTER_WHEN_HIGH = 0x10 };

/* octave in bits 9-11, note in bits 0-8 */
static int frequency_of(const struct Opll *chip, int channel)
{
    return (chip->reg[KEY + channel] & 15) << 8 | chip->reg[FREQUENCY + channel];
}

/* ---- phase ------------------------------------------------------------------------------------------------------------- */

static void step_phase(struct Opll *chip, int number)
{
    static const uint8_t multiples[16] = { 1, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 20, 24, 24, 30, 30 };      /* in halves */
    static const int8_t vibrato[8][8] = {                 /* note, eighth of a period */
        { 0 }, { 0, 0, 1, 0, 0, 0, -1, 0 }, { 0, 1, 2, 1, 0, -1, -2, -1 }, { 0, 1, 3, 1, 0, -1, -3, -1 },
        { 0, 2, 4, 2, 0, -2, -4, -2 }, { 0, 2, 5, 2, 0, -2, -5, -2 }, { 0, 3, 6, 3, 0, -3, -6, -3 }, { 0, 3, 7, 3, 0, -3, -7, -3 },
    };
    int settings = instrument_of(chip, number / 2)[number & 1], frequency = frequency_of(chip, number / 2);
    int note = frequency & 0x1FF, octave = frequency >> 9, bend = 0;

    if (settings & VIBRATO)
        bend = vibrato[note >> 6][chip->time >> 10 & 7];
    chip->op[number].phase += (uint32_t)((note * 2 + bend) * multiples[settings & 15]) << octave >> 2;
    chip->op[number].phase &= (1u << PHASE_BITS) - 1;
}

/* ---- envelope ---------------------------------------------------------------------------------------------------------- */

/* The speed of the envelope in its present state: 0 to 15 and a quarter of a step in bits 0-1. */
static int envelope_rate(const struct Opll *chip, int number)
{
    const struct OpllOperator *op = &chip->op[number];
    const uint8_t *instrument = instrument_of(chip, number / 2);
    int settings = instrument[number & 1], attack_decay = instrument[4 + (number & 1)], release = instrument[6 + (number & 1)] & 15;
    int frequency = frequency_of(chip, number / 2), rate;

    if (!is_carrier(number) && !is_single_drum(chip, number) && !op->key)
        return 0;                             /* a modulator stays as it is after the key was released */
    switch (op->state) {
    case DAMP:
        rate = 12;
        break;
    case ATTACK:
        rate = attack_decay >> 4;
        break;
    case DECAY:
        rate = attack_decay & 15;
        break;
    case SUSTAIN:
        rate = settings & HOLDS ? 0 : release;
        break;
    default:
        rate = chip->reg[KEY + number / 2] & KEEP_SOUNDING ? 5 : settings & HOLDS ? release : 7;
    }
    if (rate == 0)
        return 0;
    rate = rate * 4 + (frequency >> (settings & FASTER_WHEN_HIGH ? 8 : 10));
    return rate > 63 ? 63 : rate;
}

/* In which of eight ticks a rate between two powers of two moves the envelope. */
static const uint8_t moves[4][8] = { { 0, 1, 0, 1, 0, 1, 0, 1 }, { 0, 1, 0, 1, 1, 1, 0, 1 }, { 0, 1, 1, 1, 0, 1, 1, 1 }, { 0, 1, 1, 1, 1, 1, 1, 1 } };

static void begin_attack(struct Opll *chip, int number)
{
    struct OpllOperator *op = &chip->op[number];

    op->state = ATTACK;
    if (envelope_rate(chip, number) >= 60) {              /* the fastest attack takes no time */
        op->state = DECAY;
        op->attenuation = 0;
    }
}

static void step_attack(struct OpllOperator *op, int rate, uint32_t time)
{
    int speed = rate >> 2, shift = 0, divisor = speed < 12 ? 13 - speed : 0;

    if (op->attenuation == 0 || speed == 0 || (time & ((1u << divisor) - 1) & ~3u))
        return;
    if (speed < 12)
        shift = moves[rate & 3][time >> divisor & 7] ? 4 : 0;
    else if (speed < 15)
        shift = 16 - speed - moves[rate & 3][(time & 12) >> 1];
    if (shift) {
        int next = op->attenuation - (op->attenuation >> shift) - 1;
        op->attenuation = next < 0 ? 0 : next;
    }
}

static void step_fall(struct OpllOperator *op, int rate, uint32_t time)
{
    int speed = rate >> 2, steps;

    if (speed == 0)
        return;
    if (speed < 13)
        steps = moves[rate & 3][time >> (13 - speed) & 7];
    else if (speed == 13)
        steps = moves[rate & 3][(time & 12) >> 1 | (time & 1)];
    else
        steps = speed == 14 ? moves[rate & 3][(time & 12) >> 1] + 1 : 2;
    op->attenuation = op->attenuation + steps > SILENT ? SILENT : op->attenuation + steps;
}

static void step_envelope(struct Opll *chip, int number)
{
    struct OpllOperator *op = &chip->op[number];
    int rate = envelope_rate(chip, number), speed = rate >> 2;
    int on_the_beat = !(chip->time & ((1u << (speed && speed < 13 ? 13 - speed : 0)) - 1));

    if (op->state == ATTACK)
        step_attack(op, rate, chip->time);
    else if (on_the_beat)
        step_fall(op, rate, chip->time);

    if (op->state == DAMP && op->attenuation >= NEARLY_SILENT && on_the_beat) {
        begin_attack(chip, number);
        if (is_single_drum(chip, number)) {
            if (number != HIGH_HAT && number != CYMBAL)   /* these two need their phases for metal() */
                op->phase = 0;
        } else if (is_carrier(number))
            op->phase = chip->op[number - 1].phase = 0;   /* the modulator begins with its carrier */
    } else if (op->state == ATTACK && op->attenuation == 0)
        op->state = DECAY;
    else if (op->state == DECAY && op->attenuation >> 3 == instrument_of(chip, number / 2)[6 + (number & 1)] >> 4)
        op->state = SUSTAIN;
}

/* ---- volume ------------------------------------------------------------------------------------------------------------- */

/* High tones are softer, as in a real instrument.  In steps of 0.375 dB. */
static int softer_when_high(int frequency, int how_much)
{
    static const uint8_t by_note[16] = { 0, 32, 40, 45, 48, 51, 53, 55, 56, 58, 59, 60, 61, 62, 63, 64 };
    int loss = 2 * by_note[frequency >> 5 & 15] - 16 * (8 - (frequency >> 9));            /* 6 dB per octave */

    return how_much == 0 || loss <= 0 ? 0 : loss >> (3 - how_much);
}

/* up and down between 0 and 13 steps, 3.7 times per second */
static int tremolo(uint32_t time)
{
    int step = time / 64 % 210;

    return step < 107 ? step / 8 : (210 - step) / 8;
}

static int volume_of(const struct Opll *chip, int number)
{
    const uint8_t *instrument = instrument_of(chip, number / 2);
    int which = number & 1, register_value = chip->reg[VOLUME + number / 2], attenuation;

    if (is_single_drum(chip, number) || is_carrier(number))
        attenuation = (is_carrier(number) ? register_value & 15 : register_value >> 4) * 8;       /* 3 dB per step */
    else
        attenuation = (instrument[2] & 63) * 2;           /* 0.75 dB per step */
    attenuation += softer_when_high(frequency_of(chip, number / 2), instrument[2 + which] >> 6) + chip->op[number].attenuation;
    if (instrument[which] & TREMOLO && !is_single_drum(chip, number))
        attenuation += tremolo(chip->time);
    return attenuation > SILENT ? SILENT : attenuation;
}

/* ---- wave ---------------------------------------------------------------------------------------------------------------- */

/* The chip has two tables: a quarter of a sine as an attenuation, and the powers of two that turn attenuations into numbers. */
static uint16_t sine_attenuation[256], power[256];        /* 256 steps = half as loud */

static void make_tables(void)
{
    const double pi = 3.14159265358979323846;

    for (int i = 0; i < 256; i++) {
        sine_attenuation[i] = (uint16_t)lround(-log2(sin((i + 0.5) * pi / 512)) * 256);
        power[i] = (uint16_t)lround(1024 * exp2((255 - i) / 256.0));
    }
}

/* The wave at a place from 0 to 1023, as loud as the operator is now. */
static int wave(struct Opll *chip, int number, int place)
{
    const uint8_t *instrument = instrument_of(chip, number / 2);
    struct OpllOperator *op = &chip->op[number];
    int half_wave = instrument[3] & (is_carrier(number) ? 0x10 : 0x08), level = 0;

    place &= WAVE - 1;
    if (op->attenuation <= NEARLY_SILENT) {
        int at = place & 256 ? 255 - (place & 255) : place & 255, attenuation = sine_attenuation[at];
        if (half_wave && place >= WAVE / 2)
            attenuation = 0xFFF;                          /* the lower half of the wave is cut off */
        attenuation += volume_of(chip, number) * 16;
        level = power[attenuation & 255] >> (attenuation >> 8);
        if (place >= WAVE / 2 && !half_wave)
            level = ~level;
        level *= 2;
    }
    op->before = op->output;
    op->output = level;
    return level;
}

static int phase_of(const struct Opll *chip, int number)
{
    return chip->op[number].phase >> PHASE_FRACTION;
}

static int channel_output(struct Opll *chip, int channel)
{
    struct OpllOperator *modulator = &chip->op[2 * channel];
    int depth = instrument_of(chip, channel)[3] & 7, feedback = depth ? (modulator->output + modulator->before) >> (9 - depth) : 0;
    int push = wave(chip, 2 * channel, phase_of(chip, 2 * channel) + feedback);

    return wave(chip, 2 * channel + 1, phase_of(chip, 2 * channel + 1) + push);
}

/* ---- drums ---------------------------------------------------------------------------------------------------------------- */

static void step_noise(struct Opll *chip, int steps)
{
    while (steps--)
        chip->noise = (chip->noise & 1 ? chip->noise ^ 0x800200 : chip->noise) >> 1;
}

/* A rattling made of the phases of two operators: neither a tone nor a noise. */
static int metal(const struct Opll *chip)
{
    int hat = phase_of(chip, HIGH_HAT), cymbal = phase_of(chip, CYMBAL);

    return ((hat >> 2 ^ hat >> 7) | (hat >> 3 ^ cymbal >> 5) | (cymbal >> 3 ^ cymbal >> 5)) & 1;
}

static int drums(struct Opll *chip, int is_metal)
{
    int sum = channel_output(chip, BASS_DRUM / 2);

    step_noise(chip, 14);
    sum += wave(chip, HIGH_HAT, is_metal ? (chip->noise & 1 ? 0x2D0 : 0x234) : (chip->noise & 1 ? 0x34 : 0xD0));
    sum += wave(chip, SNARE_DRUM, phase_of(chip, SNARE_DRUM) & 0x100 ? (chip->noise & 1 ? 0x300 : 0x200) : (chip->noise & 1 ? 0 : 0x100));
    step_noise(chip, 2);
    sum += wave(chip, TOM, phase_of(chip, TOM));
    sum += wave(chip, CYMBAL, is_metal ? 0x300 : 0x100);
    step_noise(chip, 2);
    return sum;
}

/* ---- the chip --------------------------------------------------------------------------------------------------------------- */

void opll_reset(struct Opll *chip)
{
    make_tables();
    memset(chip, 0, sizeof *chip);
    chip->noise = 1;
    for (int number = 0; number < 18; number++) {
        chip->op[number].attenuation = SILENT;
        chip->op[number].state = RELEASE;
    }
}

static int key_of(const struct Opll *chip, int number)
{
    static const uint8_t drum_bits[6] = { 0x10, 0x10, 0x01, 0x08, 0x04, 0x02 };

    return (chip->reg[KEY + number / 2] & KEY_ON) ||
           (number >= BASS_DRUM && rhythm_mode(chip) && (chip->reg[RHYTHM] & drum_bits[number - BASS_DRUM]));
}

void opll_write(struct Opll *chip, int reg, uint8_t value)
{
    chip->reg[reg & 0x3F] = value;
    for (int number = 0; number < 18; number++) {
        struct OpllOperator *op = &chip->op[number];
        int key = key_of(chip, number) != 0;
        if (key && !op->key)
            op->state = DAMP;
        else if (!key && op->key && (is_carrier(number) || is_single_drum(chip, number)))
            op->state = RELEASE;
        op->key = key;
    }
}

int opll_sample(struct Opll *chip)
{
    int is_metal = metal(chip), sum = 0;

    chip->time++;
    for (int number = 0; number < 18; number++) {
        step_phase(chip, number);
        step_envelope(chip, number);
    }
    for (int channel = 0; channel < 6; channel++)
        sum -= channel_output(chip, channel) / 2;
    if (rhythm_mode(chip))
        return sum + drums(chip, is_metal);               /* the drums are twice as loud */
    step_noise(chip, 18);
    for (int channel = 6; channel < 9; channel++)
        sum -= channel_output(chip, channel) / 2;
    return sum;
}

/* ---- many samples at once ------------------------------------------------------------------------------------------------------ */

enum { AT_MOST = 64 };                        /* tremolo and vibrato stand still for so long at most */

/* What stays the same for an operator meanwhile. */
struct Constant {
    uint32_t step;                            /* of the phase */
    uint32_t off_the_beat;                    /* the envelope moves when none of these bits of the time is set; only SUSTAIN and RELEASE */
    int quieter, rate, half_wave;
};

/* The same as step_noise() for up to nine steps: what goes out below comes in above. */
static uint32_t noise_later(uint32_t noise, int steps)
{
    uint32_t out = noise & ((1u << steps) - 1);

    return noise >> steps ^ out << (23 - steps) ^ out << (9 - steps);
}

static void read_envelope(struct Opll *chip, int number, struct Constant *c)
{
    int speed;

    c->rate = envelope_rate(chip, number);
    speed = c->rate >> 2;
    c->off_the_beat = speed ? (1u << (speed < 13 ? 13 - speed : 0)) - 1 : 0xFFFFFFFF;
}

static inline int quick_wave(struct OpllOperator *op, const struct Constant *c, int place)
{
    int level = 0;

    if (op->attenuation <= NEARLY_SILENT) {
        int attenuation = op->attenuation + c->quieter;
        place &= WAVE - 1;
        attenuation = (attenuation > SILENT ? SILENT : attenuation) * 16 +
                      (c->half_wave && place >= WAVE / 2 ? 0xFFF : sine_attenuation[place & 256 ? 255 - (place & 255) : place & 255]);
        level = power[attenuation & 255] >> (attenuation >> 8);
        if (place >= WAVE / 2 && !c->half_wave)
            level = ~level;
        level *= 2;
    }
    op->before = op->output;
    op->output = level;
    return level;
}

/* One channel that is no drum.  Subtracts its half from every sample.  The time before the first sample is chip->time; it is the caller's. */
static void run_channel(struct Opll *chip, int channel, int *out, int samples)
{
    struct OpllOperator *op = &chip->op[2 * channel];
    const uint8_t *instrument = instrument_of(chip, channel);
    int depth = instrument[3] & 7;
    uint32_t before = chip->time;
    struct Constant c[2];

    chip->time = before + 1;
    for (int which = 0; which < 2; which++) {
        int number = 2 * channel + which;
        uint32_t phase = op[which].phase;
        uint8_t attenuation = op[which].attenuation;

        op[which].phase = 0;                              /* how far one step goes, and how much quieter it is without its envelope */
        step_phase(chip, number);
        c[which].step = op[which].phase;
        op[which].phase = phase;
        op[which].attenuation = 0;
        c[which].quieter = volume_of(chip, number);
        op[which].attenuation = attenuation;
        c[which].half_wave = instrument[3] & (which ? 0x10 : 0x08);
        read_envelope(chip, number, &c[which]);
    }
    for (int i = 0; i < samples; i++) {
        uint32_t time = before + 1 + i;

        for (int which = 0; which < 2; which++) {
            op[which].phase = (op[which].phase + c[which].step) & ((1u << PHASE_BITS) - 1);
            if (op[which].state >= SUSTAIN) {
                if (!(time & c[which].off_the_beat) && c[which].rate >> 2)
                    step_fall(&op[which], c[which].rate, time);
                continue;
            }
            int state = op[which].state;
            chip->time = time;
            step_envelope(chip, 2 * channel + which);
            if (op[which].state != state)
                read_envelope(chip, 2 * channel + which, &c[which]);
        }
        if (op[1].attenuation > NEARLY_SILENT && op[0].attenuation > NEARLY_SILENT) {
            for (int which = 0; which < 2; which++) {
                op[which].before = op[which].output;
                op[which].output = 0;
            }
            continue;
        }
        int feedback = depth ? (op[0].output + op[0].before) >> (9 - depth) : 0;
        int push = quick_wave(&op[0], &c[0], (int)(op[0].phase >> PHASE_FRACTION) + feedback);
        out[i] -= quick_wave(&op[1], &c[1], (int)(op[1].phase >> PHASE_FRACTION) + push) / 2;
    }
    chip->time = before;
}

void opll_run(struct Opll *chip, int *out, int samples)
{
    while (samples > 0) {
        uint32_t time = chip->time;
        int now = AT_MOST - (int)((time + 1) % AT_MOST), channels = rhythm_mode(chip) ? 0 : 9;

        if (now > samples)
            now = samples;
        if (!channels) {                                  /* the drums hang together, sample by sample */
            for (int i = 0; i < now; i++)
                out[i] = opll_sample(chip);
        } else {
            memset(out, 0, now * sizeof *out);
            for (int channel = 0; channel < channels; channel++)
                run_channel(chip, channel, out, now);
            for (int i = 0; i < now; i++)
                chip->noise = noise_later(noise_later(chip->noise, 9), 9);
            chip->time = time + now;
        }
        out += now;
        samples -= now;
    }
}
