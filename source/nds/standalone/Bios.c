/* Bios.c - the longer functions of BiosAsm.s.  They run as a part of the game, in user mode. */
#include "common.h"

/* control: how many; bit 24: always the same one; bit 26: words */
/* Avoid post-indexed accesses to GBA bus addresses. A DS data abort may
 * already have applied the instruction writeback before the bus emulator
 * resumes it. Keep address updates separate from the actual bus access. */
static inline u32 bios_readWord(u32 address)
{
    u32 value;
    __asm__ volatile ("ldr %0, [%1]" : "=r"(value) : "r"(address) : "memory");
    return value;
}
static inline u32 bios_readHalf(u32 address)
{
    u32 value;
    __asm__ volatile ("ldrh %0, [%1]" : "=r"(value) : "r"(address) : "memory");
    return value;
}
static inline void bios_writeWord(u32 address, u32 value)
{
    __asm__ volatile ("str %1, [%0]" : : "r"(address), "r"(value) : "memory");
}
static inline void bios_writeHalf(u32 address, u32 value)
{
    __asm__ volatile ("strh %1, [%0]" : : "r"(address), "r"(value) : "memory");
}
void bios_cpuSet(u32 from, u32 to, u32 control)
{
    u32 count = control & 0x1FFFFF;
    u32 step = !(control & (1u << 24));
    if (control & (1u << 26)) {
        from &= ~3u;
        to &= ~3u;
        for (; count; --count) {
            u32 value = bios_readWord(from);
            bios_writeWord(to, value);
            from += step * 4;
            to += 4;
        }
    } else {
        from &= ~1u;
        to &= ~1u;
        for (; count; --count) {
            u32 value = bios_readHalf(from);
            bios_writeHalf(to, value);
            from += step * 2;
            to += 2;
        }
    }
}

void bios_cpuFastSet(u32 from, u32 to, u32 control)
{
    bios_cpuSet(from, to, ((control + 7) & 0x1FFFF8) | (control & 1 << 24) | 1 << 26);
}

/* The source is read word by word: every access to the cartridge takes its time. */
struct Source { u32 word, address; };

static inline u32 next_byte(struct Source *s)
{
    if (!(s->address & 3))
        s->word = *(const vu32 *)s->address;
    return s->word >> 8 * (s->address++ & 3) & 0xFF;
}

static void unpack(u32 from, u32 to, int in_halves)
{
    struct Source s = { *(const vu32 *)(from & ~3), from };
    u32 size, half = 0;

    size = next_byte(&s);
    size = next_byte(&s);
    size |= next_byte(&s) << 8;
    size |= next_byte(&s) << 16;
    for (u32 at = 0; at < size;) {
        u32 flags = next_byte(&s);
        for (int i = 0; i < 8 && at < size; i++, flags <<= 1) {
            u32 count = 1, distance = 0, byte = 0;
            if (flags & 0x80) {
                u32 one = next_byte(&s);
                distance = ((one & 15) << 8 | next_byte(&s)) + 1;
                count = (one >> 4) + 3;
            } else {
                byte = next_byte(&s);
            }
            for (; count && at < size; count--, at++) {
                if (distance) {
                    u32 address = to + at - distance;
                    byte = in_halves ? *(const vu16 *)(address & ~1) >> 8 * (address & 1) & 0xFF : *(const vu8 *)address;
                }
                if (!in_halves) {
                    *(vu8 *)(to + at) = byte;
                } else if (at & 1) {
                    *(vu16 *)(to + at - 1) = half | byte << 8;
                } else {
                    half = byte;
                }
            }
        }
    }
}

void bios_lz77ToMemory(u32 from, u32 to) { unpack(from, to, 0); }
void bios_lz77ToVideo(u32 from, u32 to) { unpack(from, to, 1); }

/* Sleeps until one of the wanted interrupts has come.  The handlers of the game note at 03FFFFF8 which ones came. */
#define NOTED       (*(vu16 *)0x03FFFFF8)
#define ALLOWED     (*(vu8 *)0x04000208)
#define SLEEP       (*(vu8 *)0x04000301)

static u32 came(u32 wanted)
{
    ALLOWED = 0;
    u32 noted = NOTED;
    NOTED = noted & ~wanted;
    ALLOWED = 1;
    return noted & wanted;
}

void bios_intrWait(u32 only_new, u32 wanted)
{
    if (only_new)
        came(wanted);
    ALLOWED = 1;
    do
        SLEEP = 0;
    while (!came(wanted));
}

void bios_vblankIntrWait(void) { bios_intrWait(1, 1); }
