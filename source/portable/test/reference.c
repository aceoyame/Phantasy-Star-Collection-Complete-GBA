/* reference.c - see reference.h */
#include "reference.h"
#include "reference_z80/z80.h"

static z80 cpu;
static struct ReferenceBus machine;

static uint8_t read_byte(void *unused, uint16_t address)
{
    (void)unused;
    return machine.read(address);
}

static void write_byte(void *unused, uint16_t address, uint8_t value)
{
    (void)unused;
    machine.write(address, value);
}

static uint8_t port_in(z80 *unused, uint8_t port)
{
    (void)unused;
    return machine.in(port);
}

static void port_out(z80 *unused, uint8_t port, uint8_t value)
{
    (void)unused;
    machine.out(port, value);
}

void reference_reset(const struct ReferenceBus *bus)
{
    machine = *bus;
    z80_init(&cpu);
    cpu.read_byte = read_byte;
    cpu.write_byte = write_byte;
    cpu.port_in = port_in;
    cpu.port_out = port_out;
}

int reference_step(int interrupt_wanted)
{
    unsigned long before = cpu.cyc;

    cpu.int_pending = interrupt_wanted;
    z80_step(&cpu);
    return cpu.cyc - before;
}

struct Registers reference_registers(void)
{
    uint8_t f = cpu.sf << 7 | cpu.zf << 6 | cpu.yf << 5 | cpu.hf << 4 | cpu.xf << 3 | cpu.pf << 2 | cpu.nf << 1 | cpu.cf;
    struct Registers r = {
        .pc = cpu.pc, .sp = cpu.sp, .af = cpu.a << 8 | f, .bc = cpu.b << 8 | cpu.c, .de = cpu.d << 8 | cpu.e,
        .hl = cpu.h << 8 | cpu.l, .ix = cpu.ix, .iy = cpu.iy, .af2 = cpu.a_ << 8 | cpu.f_, .bc2 = cpu.b_ << 8 | cpu.c_,
        .de2 = cpu.d_ << 8 | cpu.e_, .hl2 = cpu.h_ << 8 | cpu.l_, .interrupt_page = cpu.i, .refresh = cpu.r,
        .iff1 = cpu.iff1, .iff2 = cpu.iff2, .halted = cpu.halted, .interrupt_mode = cpu.interrupt_mode,
    };

    return r;
}

void reference_set_registers(const struct Registers *r)
{
    uint8_t f = r->af;

    cpu.pc = r->pc, cpu.sp = r->sp, cpu.ix = r->ix, cpu.iy = r->iy;
    cpu.a = r->af >> 8;
    cpu.sf = f >> 7 & 1, cpu.zf = f >> 6 & 1, cpu.yf = f >> 5 & 1, cpu.hf = f >> 4 & 1;
    cpu.xf = f >> 3 & 1, cpu.pf = f >> 2 & 1, cpu.nf = f >> 1 & 1, cpu.cf = f & 1;
    cpu.b = r->bc >> 8, cpu.c = r->bc, cpu.d = r->de >> 8, cpu.e = r->de, cpu.h = r->hl >> 8, cpu.l = r->hl;
    cpu.a_ = r->af2 >> 8, cpu.f_ = r->af2, cpu.b_ = r->bc2 >> 8, cpu.c_ = r->bc2;
    cpu.d_ = r->de2 >> 8, cpu.e_ = r->de2, cpu.h_ = r->hl2 >> 8, cpu.l_ = r->hl2;
    cpu.i = r->interrupt_page, cpu.r = r->refresh, cpu.iff1 = r->iff1, cpu.iff2 = r->iff2;
    cpu.halted = r->halted, cpu.interrupt_mode = r->interrupt_mode;
}
