#pragma once
#ifdef __cplusplus
extern "C" {
#endif

void mixer_init(void);

/// @brief Called for each piece of the cartridge that comes from the card.
void mixer_patchRomBlock(u32 romBlock, u32* block);

#ifdef __cplusplus
}
#endif
