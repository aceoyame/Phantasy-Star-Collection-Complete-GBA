#pragma once
#ifdef __cplusplus
extern "C" {
#endif

/// @brief Turns the lower screen on. The save memory has to be there already.
void ls9_init(void);

/// @brief Says why the collection cannot be played and stays there. The number is an enum LowerScreenMessage.
void ls9_stop(int message);

/// @brief Called in each vertical blank (VBlankIrq.s) with a small stack.
void ls9_vblank(void);

#ifdef __cplusplus
}
#endif
