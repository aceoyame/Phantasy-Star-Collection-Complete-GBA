#pragma once
#define SDC_BLOCK_MASK 0xFFF
extern u8 *rom;
static inline const void *sdc_getRomBlock(u32 address) { return rom + (address & 0x1FFF000); }
