@ BiosAsm.s - the few functions of a GBA's own ROM that the collection calls.  Written for this program after what they are known to do;
@ nothing in here comes from the original.  All of it runs as a part of the game: vmMSR and its relatives are for the virtual machine.
.section ".text", "ax"
.altmacro
.arm

#include "AsmMacros.inc"
#include "VirtualMachine/VMUndefinedInstructions.inc"

arm_func bios_start
    mov r0, #0x92
    vmMSR cpsr, r0                      @ interrupts
    ldr sp,= 0x03007FA0
    mov r0, #0x93
    vmMSR cpsr, r0                      @ these functions
    ldr sp,= 0x03007FE0
    mov r0, #0x1F
    vmMSR cpsr, r0                      @ the game
    ldr sp,= 0x03007F00
    mov r0, #0
    mov r1, #0
    mov r2, #0
    mov r3, #0
    mov lr, #0x08000000
    bx lr

@ Where a game's interrupt handler returns to.  Its registers were kept by vm_irq.
arm_func bios_irqReturn
    ldmfd sp!, {r0-r3, r12, lr}
.global bios_irqReturnInstruction
bios_irqReturnInstruction:
    vmSUBS pc, lr, 4

@ A call from the game.  Its number is in the instruction before the return address.  The functions use the stack of the game, because
@ that of this mode is only 64 bytes away from that of the interrupts.
arm_func bios_swi
    push {r2, r4, r5, lr}
    ldrb r4, [lr, #-2]
    vmMRS r5, spsr
    and r12, r5, #0x80                  @ interrupts as the game had them
    orr r12, r12, #0x1F
    vmMSR cpsr, r12
    push {r5, lr}
    cmp r4, #0x12
        movhi r4, #3
    ldr r12,= functions
    ldr r12, [r12, r4, lsl #2]
    blx r12
    pop {r5, lr}
    mov r12, #0x93
    vmMSR cpsr, r12
    vmMSR spsr, r5
    pop {r2, r4, r5, lr}
    vmSUBS pc, lr, 0

nothing:
    bx lr

halt:
    mov r12, #0x04000000
    mov r3, #0
    strb r3, [r12, #0x301]
    bx lr

@ r0 / r1: the quotient in r0, the rest in r1, the quotient without its sign in r3.  One bit after the other, but only as many as
@ there can be.
divide:
    cmp r1, #0
        bxeq lr
    push {r4, r5}
    eor r4, r0, r1                      @ sign of the quotient
    mov r5, r0                          @ and of the rest
    cmp r0, #0
        rsblt r0, r0, #0
    cmp r1, #0
        rsblt r1, r1, #0
    clz r2, r1
    clz r12, r0
    subs r2, r2, r12                    @ so many places can the divisor go up
    mov r3, #0
    blt 2f
1:
    subs r12, r0, r1, lsl r2
        movhs r0, r12
    adc r3, r3, r3
    subs r2, r2, #1
    bge 1b
2:
    mov r1, r0
    mov r0, r3
    cmp r4, #0
        rsblt r0, r0, #0
    cmp r5, #0
        rsblt r1, r1, #0
    pop {r4, r5}
    bx lr

.balign 4
functions:
    .word bios_softReset, nothing, halt, nothing            @ 0
    .word bios_intrWait, bios_vblankIntrWait, divide, nothing         @ 4
    .word nothing, nothing, nothing, bios_cpuSet            @ 8
    .word bios_cpuFastSet, nothing, nothing, nothing        @ C
    .word nothing, bios_lz77ToMemory, bios_lz77ToVideo      @ 10

@ the short way back to the beginning
bios_softReset:
    mov r0, #0xD3
    vmMSR cpsr, r0
    b bios_start

.pool
.end
