/* BitmapMode.c - the bitmap mode of the GBA: display mode 4, 240 x 160 dots of one byte.  The battles of Phantasy Star IV use it.
 *
 * A line of the bitmap is 240 bytes long in the memory of a GBA, but 256 on a DS.  Instead of keeping a second copy with longer lines,
 * two backgrounds show the memory as it is, as a bitmap 256 dots wide.  Line y of the game begins at byte 240 * y: background 2 shows
 * it from there to the end of a line of 256, background 3 goes on with the start of the next one.  Both get a new place in each line.
 *
 * The modes 3 and 5 are not used by any game of the collection. */
#include "common.h"
#include <libtwl/dma/dmaNitro.h>
#include <libtwl/gfx/gfx.h>
#include <libtwl/gfx/gfxStatus.h>
#include "cp15.h"
#include "Emulator/IoRegisters.h"
#include "GbaIoRegOffsets.h"
#include "BitmapMode.h"

enum { LINE = 240, LONG_LINE = 256, LINES = 160, SCREEN_LINES = 193, REGISTERS = 8, NOWHERE = -256 * 256 };

/* the registers 04000020 to 0400003F for each line: slope of background 2, its place, slope of background 3, its place */
[[gnu::section(".ewram.bss"), gnu::aligned(32)]] static u32 sLines[SCREEN_LINES][REGISTERS];
static u32 sIsBitmap, sShift = 1;               /* words, see LowerScreen9.cpp; the shift is never 1 */

#define EMULATED16(offset) (*(vu16*)&emu_ioRegisters[offset])
#define EMULATED32(offset) (*(vs32*)&emu_ioRegisters[offset])
#define FIRST_REGISTER     0x04000020

/* The game may move the picture by whole dots; the second page of the bitmap begins 32 long lines behind its 16 KB block. */
static void makeLines(int shiftX, int shiftY, int firstLine)
{
    for (int y = 0; y < SCREEN_LINES; y++)
    {
        const int from = LINE * (y + shiftY), isThere = y + shiftY >= 0 && y + shiftY < LINES;
        const int column = from % LONG_LINE, line = from / LONG_LINE + firstLine;
        u32* r = sLines[y];
        r[0] = r[4] = 0x100;                    /* one dot to the right for each dot */
        r[1] = r[5] = 0;
        r[2] = (column + shiftX) * 256;
        r[3] = isThere ? line * 256 : NOWHERE;
        r[6] = (column + shiftX - LONG_LINE) * 256;
        r[7] = isThere ? (line + 1) * 256 : NOWHERE;
    }
    dc_drainWriteBuffer();
}

static void startLines(void)
{
    const int x = EMULATED32(GBA_REG_OFFS_BG2X) << 4 >> 12, y = EMULATED32(GBA_REG_OFFS_BG2Y) << 4 >> 12;
    const int isSecond = EMULATED16(GBA_REG_OFFS_DISPCNT) >> 4 & 1;
    const u32 shift = (x & 0xFFF) << 16 | (y & 0xFFF) << 4 | isSecond << 1;

    if (shift != sShift)
    {
        sShift = shift;
        makeLines(x, y, isSecond ? 32 : 0);
    }
    REG_DMA0CNT = 0;
    for (int i = 0; i < REGISTERS; i++)
        ((vu32*)FIRST_REGISTER)[i] = sLines[0][i];
    REG_DMA0SAD = (u32)sLines[1];
    REG_DMA0DAD = FIRST_REGISTER;
    /* words, at the end of each visible line, again and again, the goal always from its start */
    REG_DMA0CNT = 1u << 31 | 2 << 27 | 1 << 26 | 1 << 25 | 3 << 21 | REGISTERS;
}

void bitmap_begin(void)
{
    sIsBitmap = true;
    if (gfx_getVCount() >= 192)
        startLines();
}

void bitmap_end(void)
{
    sIsBitmap = false;
    REG_DMA0CNT = 0;
    for (int i = 0; i < REGISTERS; i++)
        ((vu32*)FIRST_REGISTER)[i] = EMULATED32(GBA_REG_OFFS_BG2PA + 4 * i);
}

void bitmap_vblank(void)
{
    if (sIsBitmap)
        startLines();
}
