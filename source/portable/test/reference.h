/* reference.h - an independent processor to compare with: superzazu's Z80 (reference_z80/, MIT licence).
 *
 * One change was made in its source: the two undocumented flags of BIT n,(HL) come from the value, as on the real chip when the
 * hidden register WZ is not known. */
#ifndef REFERENCE_H
#define REFERENCE_H
#include <stdint.h>

struct Registers {
    uint16_t pc, sp, af, bc, de, hl, ix, iy, af2, bc2, de2, hl2;
    uint8_t interrupt_page, refresh, iff1, iff2, halted, interrupt_mode;
};

/* the machine around it */
struct ReferenceBus {
    uint8_t (*read)(uint16_t address);
    void (*write)(uint16_t address, uint8_t value);
    uint8_t (*in)(uint8_t port);
    void (*out)(uint8_t port, uint8_t value);
};

void reference_reset(const struct ReferenceBus *bus);
int reference_step(int interrupt_wanted);     /* one instruction, and an interrupt if one was wanted.  Returns the T states */
struct Registers reference_registers(void);
void reference_set_registers(const struct Registers *r);
#endif
