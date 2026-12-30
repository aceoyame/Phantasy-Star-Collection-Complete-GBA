#pragma once
#ifdef __cplusplus
extern "C" {
#endif

/// @brief The game has switched to its bitmap mode (4) or away from it.
void bitmap_begin(void);
void bitmap_end(void);

/// @brief Called in each vertical blank.
void bitmap_vblank(void);

#ifdef __cplusplus
}
#endif
