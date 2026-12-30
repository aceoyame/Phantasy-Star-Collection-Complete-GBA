@ MixerPatchesAsm.s - the music mixers of II and III write new instructions over their own when the length of a wave changes.  The first
@ processor of a DS keeps the old ones in its instruction cache: the wave would be played with a wrong step.  So the last of these writes
@ is done here, and the instruction cache is emptied after it.  The game gets here by a swi that patch_mixers() puts into the pieces of
@ the cartridge (PatchSwiAsm.s).
.section ".itcm", "ax"
.altmacro
.arm

.macro mixerPatch name, store:vararg
.global mixer_\name
mixer_\name:
    \store
    mcr p15, 0, r0, c7, c5, 0           @ instruction cache
    movs pc, lr
.endm

mixerPatch threeOneWave, str r2, [r9, #-52]
mixerPatch threeTwoWaves, str r11, [r2, #-52]
mixerPatch twoOneWave, str r2, [r9, #-40]
mixerPatch twoTwoWaves, str r11, [r2, #-36]

.end
