@ TranslatorAsm.s - the ways into Translator.c
.section ".itcm", "ax"
.altmacro

#include "AsmMacros.inc"
#include "VirtualMachine/VMDtcmDefs.inc"

@ The game jumps to an address of the cartridge, or to one where nothing can be.
arm_func memu_prefetchAbort
    sub lr, lr, #4
    ldr sp,= dtcmStackEnd
    sub sp, sp, #64
    str lr, [sp, #60]                   @ the place
    stmia sp, {r0-lr}^                  @ of the user mode
    nop
    mrs r1, spsr
    mov r0, lr
    tst r1, #0x20
        orrne r0, r0, #1                @ Thumb
    mov r1, sp
    bl tr_find
    str r0, [sp, #60]
    mrs r1, spsr
    bic r1, r1, #0x20                   @ translated code is always ARM code
    msr spsr_cxsf, r1
    ldmia sp, {r0-lr}^
    nop
    add sp, sp, #60
    ldmfd sp!, {lr}
    movs pc, lr

@ A trap in the translated code.  r11: its address + 4; lr: the instruction; in FIQ mode, with a stack of its own.
.macro trapFromRm rm
arm_func tr_armTrap\rm
.endm
generate trapFromRm, 16
    sub sp, sp, #64
    stmia sp, {r0-lr}^
    nop
    mov r0, lr
    sub r1, r11, #4
    mov r2, sp
    ldr r3, [r12, #(vm_undefinedSpsr - vm_armUndefinedDispatchTable)]
    bl tr_trap
    ldr r12, [sp, #60]
    mov r8, r0
    ldmia sp, {r0-lr}^
    nop
    add sp, sp, #64
    ldr r12,= vm_undefinedSpsr
    ldr r10, [r12]
    bic r10, r10, #0x20
    tst r8, #1
        orrne r10, r10, #0x20
    bic r8, r8, #1
    msr spsr_cxsf, r10
    movs pc, r8

.pool

.section ".dtcm", "aw"

.balign 64
.global tr_armTrapTable
tr_armTrapTable:
.macro trapEntry rm
    .word tr_armTrap\rm
.endm
generate trapEntry, 16

.section ".ewram.bss", "aw", %nobits
.balign 4
@ Interrupts of the game that have not come back.
.global tr_interrupts
tr_interrupts:
    .space 4

.end
