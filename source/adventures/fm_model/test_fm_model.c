/* test_fm_model.c - plays a fixed sequence of random register writes and compares a checksum of the sound with the known one.
 *
 *     gcc -O2 -o test_fm_model test_fm_model.c fm_model.c && ./test_fm_model
 *
 * If you change the sound on purpose, listen first and then put the new number here. */
#include <stdio.h>
#include "fm_model.h"

#define KNOWN 0x28481613u

static unsigned seed = 1;

static unsigned random_number(unsigned limit)
{
    seed = seed * 1103515245u + 12345;
    return (seed >> 16 & 0x7FFF) % limit;
}

/* a write as a game might do it: many keys and frequencies, some instrument settings */
static uint32_t random_event(void)
{
    unsigned kind = random_number(10), port = random_number(2), reg, data = random_number(256);

    if (kind < 3)
        return 0x28 << 8 | random_number(7) | (data & 0xF0);
    if (kind < 5)
        reg = 0xA0 + random_number(0x18);
    else
        reg = 0x30 + random_number(0x60);
    if ((reg & 0xF0) == 0x40)
        data = random_number(60);                         /* mostly loud */
    return port << 16 | reg << 8 | data;
}

int main(void)
{
    uint32_t checksum = 2166136261u;

    for (int song = 0; song < 100; song++) {
        static struct Ym chip;
        ym_init(&chip, 13618);
        for (int slot = 0; slot < 300; slot++) {
            uint16_t times[40];
            uint32_t events[40];
            int32_t mix[228] = { 0 };
            int count = random_number(40), line = 0;
            for (int i = 0; i < count; i++) {
                line += random_number(12);
                times[i] = line > 261 ? 261 : line;
                events[i] = random_event();
            }
            ym_slot(&chip, times, events, count, 0, mix);
            for (int i = 0; i < 228; i++)
                checksum = (checksum ^ (uint32_t)mix[i]) * 16777619u;
        }
    }
    printf("%08X %s\n", (unsigned)checksum, checksum == KNOWN ? "as expected" : "DIFFERENT");
    return checksum != KNOWN;
}
