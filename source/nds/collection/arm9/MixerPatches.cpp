/* MixerPatches.cpp - see MixerPatchesAsm.s */
#include "common.h"
#include "Patches/PatchSwi.h"
#include "SdCache/SdCacheDefs.h"
#include "MixerPatches.h"

extern "C" void mixer_threeOneWave(void);
extern "C" void mixer_threeTwoWaves(void);
extern "C" void mixer_twoOneWave(void);
extern "C" void mixer_twoTwoWaves(void);

/* place in the cartridge, the instruction there, what is done instead */
static const struct { u32 offset, store; void (*patch)(void); } sStores[] =
{
    { 0x1F8A00, 0xE5092034, mixer_threeOneWave },
    { 0x1F8AE8, 0xE502B034, mixer_threeTwoWaves },
    { 0x53C318, 0xE5092028, mixer_twoOneWave },
    { 0x53C400, 0xE502B024, mixer_twoTwoWaves },
};
enum { STORES = sizeof(sStores) / sizeof(*sStores) };

static u32 sCalls[STORES];                      /* swi instead of the store */
extern "C" { u32 mixer_found; }                               /* for the tests: one bit for each */

void mixer_init(void)
{
    for (u32 i = 0; i < STORES; i++)
        sCalls[i] = ARM_PATCH_SWI(patch_addSwiPatch((void*)sStores[i].patch));
}

void mixer_patchRomBlock(u32 romBlock, u32* block)
{
    for (u32 i = 0; i < STORES; i++)
    {
        if (sStores[i].offset / SDC_BLOCK_SIZE != romBlock)
            continue;
        u32* instruction = &block[sStores[i].offset % SDC_BLOCK_SIZE / 4];
        if (*instruction == sStores[i].store)
        {
            *instruction = sCalls[i];
            mixer_found |= 1 << i;
        }
    }
}
