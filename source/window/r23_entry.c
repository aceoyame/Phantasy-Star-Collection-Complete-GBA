/* LLVM update for pinned R22 only. The R2 full build resets these inside battle.c. */
#include "battle.h"
_Static_assert(__builtin_offsetof(struct FightMemory, destruct) == 0x49e4, "R22 state layout");
_Static_assert(__builtin_offsetof(struct FightMemory, black_wave) == 0x49e8, "R22 extension");
u32 start_r23_fight(u32 (*fight)(u32), u32 argument)
{
    FIGHT->destruct = FIGHT->black_wave = FIGHT->casting = FIGHT->current_combo = 0;
    return fight_and_keep_map(fight, argument);
}
