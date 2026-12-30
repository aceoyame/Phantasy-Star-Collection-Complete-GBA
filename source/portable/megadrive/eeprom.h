/* eeprom.h - the chip X24C01 that keeps 128 bytes on the cartridge of the text adventures.
 *
 * It hangs on two wires, a clock and a data line.  The program moves both by writing to 200001 (bit 0 data, bit 1 clock) and reads
 * the data line at the same address. */
#ifndef EEPROM_H
#define EEPROM_H
#include <stdint.h>

struct Eeprom {
    uint8_t data[128];
    uint8_t clock, line;                      /* what the processor puts on the wires */
    uint8_t answer;                           /* what the chip puts on the data line; the line is 1 only if both say 1 */
    uint8_t phase, bit, had_clock;
    uint8_t shift, address;
};

void eeprom_reset(struct Eeprom *e);          /* the data stay */
void eeprom_write(struct Eeprom *e, uint8_t value);
uint8_t eeprom_read(const struct Eeprom *e);
#endif
