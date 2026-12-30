/* eeprom.c - see eeprom.h
 *
 * A transfer: start (the data line falls while the clock is 1), a byte with the address and whether to read, then bytes of data,
 * then stop (the data line rises while the clock is 1).  After every eight bits there is a ninth, with which the receiver says that
 * it has understood: 0. */
#include "eeprom.h"

enum Phase { NOTHING, ADDRESS, WRITING, READING };

void eeprom_reset(struct Eeprom *e)
{
    e->clock = e->line = e->answer = 1;
    e->phase = NOTHING;
    e->bit = e->had_clock = 0;
}

static void begin(struct Eeprom *e)
{
    e->phase = ADDRESS;
    e->bit = e->had_clock = e->shift = 0;
    e->answer = 1;
}

static void end(struct Eeprom *e)
{
    e->phase = NOTHING;
    e->answer = 1;
}

/* The clock goes up: the receiver looks at the data line. */
static void look(struct Eeprom *e, int line)
{
    e->had_clock = 1;
    if (e->phase == READING) {
        if (e->bit == 8 && line)                          /* the processor does not want more */
            end(e);
    } else if (e->bit < 8)
        e->shift = e->shift << 1 | line;
}

static void next_byte(struct Eeprom *e)
{
    e->bit = 0;
    e->answer = 1;
    if (e->phase == ADDRESS)
        e->phase = e->shift & 1 ? READING : WRITING;
    e->shift = 0;
    if (e->phase == READING) {
        e->shift = e->data[e->address];
        e->address = (e->address + 1) & 127;
        e->answer = e->shift >> 7;
    }
}

/* The clock goes down: the sender puts the next bit on the data line. */
static void go_on(struct Eeprom *e)
{
    if (!e->had_clock || e->phase == NOTHING)
        return;
    e->had_clock = 0;
    if (++e->bit == 9)
        next_byte(e);
    else if (e->bit == 8) {
        if (e->phase == ADDRESS)
            e->address = e->shift >> 1;
        else if (e->phase == WRITING) {
            e->data[e->address] = e->shift;
            e->address = (e->address & ~3) | ((e->address + 1) & 3);       /* it writes in groups of four */
        }
        e->answer = e->phase == READING;                  /* 0: understood */
    } else if (e->phase == READING)
        e->answer = e->shift >> (7 - e->bit) & 1;
}

void eeprom_write(struct Eeprom *e, uint8_t value)
{
    int line = value & 1, clock = value >> 1 & 1;

    if (e->clock && clock) {
        if (e->line && !line)
            begin(e);
        else if (!e->line && line)
            end(e);
    } else if (clock)
        look(e, line);
    else if (e->clock)
        go_on(e);
    e->line = line;
    e->clock = clock;
}

uint8_t eeprom_read(const struct Eeprom *e)
{
    return e->line & e->answer;
}
