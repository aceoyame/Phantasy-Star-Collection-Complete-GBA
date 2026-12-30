/* SaveStack.s - the stack for writing to the card in a vertical blank (VBlankIrq.s): the one for interrupts is too small */
.section ".ewram.bss", "aw", %nobits
.balign 8
    .space 2048
.global sav_stackEnd
sav_stackEnd:
.end
