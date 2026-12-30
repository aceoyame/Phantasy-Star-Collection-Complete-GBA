/* LowerScreen9.c - the first processor's part of the lower screen: it brings what the second one has drawn to the video memory, bank B,
 * which that screen shows dot for dot.  It also sees to the size of the picture on the upper screen. */
#include "common.h"
#include <libtwl/dma/dmaNitro.h>
#include <libtwl/gfx/gfx.h>
#include <libtwl/gfx/gfxBackground.h>
#include <libtwl/gfx/gfxOam.h>
#include <libtwl/gfx/gfxStatus.h>
#include <libtwl/gfx/gfxWindow.h>
#include <libtwl/mem/memVram.h>
#include <string.h>
#include "cp15.h"
#include "Emulator/IoRegisters.h"
#include "GbaIoRegOffsets.h"
#include "LowerScreenShared.h"
#include "Save/Save.h"
#include "BitmapMode.h"
#include "LowerScreen9.h"

/* The static variables of this program lie in video memory, where no single bytes can be written: all of them are words. */

#define LOWER_VRAM          0x06820000
#define ROW_WORDS           (LOWER_SCREEN_WIDTH * 8 / 2)
#define ROWS_PER_PICTURE    2

/* ---- the picture on the upper screen ----
 *
 * One picture is background 3 of the second display engine, the next one consists of sprites, and so on.  A large picture has the same
 * dots in each place both times, or it would flicker: 16 columns (or rows) of a sprite may only lie where the background agrees.
 * tests/test_nds.py compares all of them. */
enum
{
    SMALL_X = 8, SMALL_Y = 16, WIDTH = 240, HEIGHT = 160,
    ACROSS = 241, DOWN = 224,                               /* dots of the picture for one of the screen, in 256ths */
    LARGE_X = 1, LARGE_Y = 4, LARGE_WIDTH = 254, LARGE_HEIGHT = 183,
    FIRST_ACROSS = 239, FIRST_DOWN = 96,                    /* place in the first dot, in 256ths */
    SPRITES = 128, HIDDEN = 0x200, AFFINE = 0x100, DOUBLE = 0x200
};

#define ENGINE_CONTROL      0x40017934
#define PICTURE_LAYERS      0x00001800                      /* background 3 and the sprites */
#define WHITE_BACKDROP      (1 << 5 | 2 << 6)               /* made brighter by BLDY */

static u32 sIsLarge;
static u32 sIsWhite;

static vu16* placeSprite(vu16* oam, int x, int y, int sourceX, int sourceY, u32 attributes)
{
    oam[0] = GFX_OAM_ATTR0_SHAPE_64_64 | GFX_OAM_ATTR0_MODE_BITMAP | attributes | (y & 0xFF);
    oam[1] = GFX_OAM_ATTR1_SIZE_64_64 | (x & 0x1FF);
    /* The picture begins 64 lines behind the start of the bank. */
    oam[2] = GFX_OAM_ATTR2_BMP_ALPHA(15) | GFX_OAM_ATTR2_PRIORITY(1) | (((sourceY + 64) >> 3 << 5) + (sourceX >> 3));
    return oam + 4;
}

static void showPicture(bool isLarge)
{
    vu16* oam = GFX_OAM_SUB;

    for (u32 i = 0; i < SPRITES; i++)
        oam[4 * i] = HIDDEN;
    if (isLarge)
    {
        gfx_setSubBg3Affine(ACROSS, 0, 0, DOWN, FIRST_ACROSS - LARGE_X * ACROSS, FIRST_DOWN - LARGE_Y * DOWN);
        oam[3] = ACROSS;
        oam[7] = 0;
        oam[11] = 0;
        oam[15] = DOWN;
        /* The first column needs a field of double size: its left edge would be cut off. */
        for (int column = 0; column < 7; column++)
            for (int row = 0; row < 3; row++)
            {
                const int half = column == 0 ? 64 : 32;
                oam = placeSprite(oam, LARGE_X + 33 + 34 * column - half, LARGE_Y + 27 + 64 * row - half, 32 * column, 56 * row - 8,
                    column == 0 ? AFFINE | DOUBLE : AFFINE);
            }
    }
    else
    {
        gfx_setSubBg3Affine(256, 0, 0, 256, -SMALL_X * 256, -SMALL_Y * 256);
        for (int x = 0; x < WIDTH; x += 64)
            for (int y = 0; y < HEIGHT; y += 64)
            {
                const int left = x > WIDTH - 64 ? WIDTH - 64 : x, top = y > HEIGHT - 64 ? HEIGHT - 64 : y;
                oam = placeSprite(oam, SMALL_X + left, SMALL_Y + top, left, top, 0);
            }
    }
    const int left = isLarge ? LARGE_X : SMALL_X, top = isLarge ? LARGE_Y : SMALL_Y;
    const int right = left + (isLarge ? LARGE_WIDTH : WIDTH), bottom = top + (isLarge ? LARGE_HEIGHT : HEIGHT);
    gfx_setSubWindow0(left, top, right, bottom);
    gfx_setSubWindow1(left, top, right, bottom);
}

/* A game may switch its picture off for a while; a GBA is white then.  The first display engine must not be switched off, for the lower
 * screen would become white, too: RegDispCnt.c only takes its layers away.  The picture is shown one frame later than it is made. */
static void showWhite(bool isWhite)
{
    REG_BLDCNT_SUB = isWhite ? WHITE_BACKDROP : 0;
    REG_DISPCNT_SUB = isWhite ? ENGINE_CONTROL & ~PICTURE_LAYERS : ENGINE_CONTROL;
}

/* ---- the size is remembered in the save memory, in a free byte of the dungeon map's header (source/ingame/dungeon_map.c) ---- */

enum { MAP_REGION = 2048, MAP_VERSION = 2, IS_LARGE = 6 };

static bool isMapRegion(void)
{
    return gSaveData[0] == 'D' && gSaveData[1] == 'M' && gSaveData[2] == 'P' && gSaveData[3] == MAP_VERSION;
}

static void rememberSize(bool isLarge)
{
    if (!isMapRegion())
    {
        const u32 blank = gSaveData[0];
        if (blank != 0 && blank != 0xFF)
            return;
        for (u32 i = 1; i < MAP_REGION; i++)
            if (gSaveData[i] != blank)
                return;
        memset(gSaveData, 0, MAP_REGION);
        gSaveData[0] = 'D';
        gSaveData[1] = 'M';
        gSaveData[2] = 'P';
        gSaveData[3] = MAP_VERSION;
    }
    gSaveData[IS_LARGE] = isLarge;
    sav_markDirty();
}

/* ---- the lower screen ---- */

static u32 sNextRow;

static void bringRows(void)
{
    /* Direct memory access reads main memory itself: nothing has to be done for the cache. */
    for (u32 looked = 0, brought = 0; looked < LOWER_SCREEN_ROWS && brought < ROWS_PER_PICTURE; looked++)
    {
        const u32 row = sNextRow;
        sNextRow = row + 1 == LOWER_SCREEN_ROWS ? 0 : row + 1;
        if (!gLowerScreen.changed[row])
            continue;
        gLowerScreen.changed[row] = 0;                      /* before the copy: more may be drawn meanwhile */
        dc_drainWriteBuffer();
        REG_DMA3SAD = (u32)&gLowerScreen.pixels[row * 8 * LOWER_SCREEN_WIDTH];
        REG_DMA3DAD = LOWER_VRAM + row * ROW_WORDS * 4;
        REG_DMA3CNT = 1u << 31 | 1 << 26 | ROW_WORDS;       /* now, words */
        while (REG_DMA3CNT >> 31);
        brought++;
    }
}

void ls9_vblank(void)
{
    dc_invalidateLine(&gLowerScreen);
    gLowerScreen.interruptHandler = *(vu32*)0x03007FFC;
    bringRows();

    const u32 isWhite = *(u16*)&emu_ioRegisters[GBA_REG_OFFS_DISPCNT] >> 7 & 1;
    if (isWhite != sIsWhite)
    {
        sIsWhite = isWhite;
        showWhite(isWhite);
    }
    const u32 isLarge = gLowerScreen.isPictureLarge;
    if (isLarge != sIsLarge)
    {
        sIsLarge = isLarge;
        showPicture(isLarge);
        rememberSize(isLarge);
    }
    bitmap_vblank();
    sav_vblank();
}

void ls9_init(void)
{
    memset((void*)LOWER_VRAM, 0, LOWER_SCREEN_WIDTH * LOWER_SCREEN_HEIGHT * 2);
    dc_invalidateLine(&gLowerScreen);
    sIsLarge = isMapRegion() && gSaveData[IS_LARGE] == 1;
    gLowerScreen.isPictureLarge = sIsLarge;
    dc_drainWriteBuffer();
    REG_BLDY_SUB = 16;
    REG_WININ_SUB = 0x3838;                                 /* background 3, sprites, the white backdrop */
    showPicture(sIsLarge);
    showWhite(false);
}

void ls9_stop(int message)
{
    memset((void*)LOWER_VRAM, 0, LOWER_SCREEN_WIDTH * LOWER_SCREEN_HEIGHT * 2);
    dc_invalidateLine(&gLowerScreen);
    gLowerScreen.message = message;
    dc_drainWriteBuffer();
    REG_DISPCNT = 0x60000;
    REG_MASTER_BRIGHT = 0;
    while (true)
    {
        while (gfx_getVCount() != 192);
        dc_invalidateLine(&gLowerScreen);
        bringRows();
        while (gfx_getVCount() == 192);
    }
}
