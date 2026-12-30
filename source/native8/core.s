@ core.s - the parts of the native 8-bit games that have to be assembler: the way in from the engine, three short helpers for
@ writing, PUSH and RET, and the way into the engine's interpreter ("the core") for single instructions.
@
@ The core keeps the Z80 in registers: r4 context, r5 PC, r6 T states left, r7 A, r8 F, r9 HL, r10 BC, r11 DE, r12 SP, r3 its table
@ of opcodes, lr context + 200h.  It runs in fast memory from 03000000 on.

 .syntax unified
 .cpu arm7tdmi
 .arm

 .equ CONTEXT,0x030040D0
 .equ CORE_AFTER_ENTRY,0x03000008       @ behind PUSH {R4-R11,LR} and LDR R4,=CONTEXT
 .equ CORE_BEGIN,0x0300000C             @ r0 = T states; the budget of the slice is not touched
 .equ CORE_LEAVE,0x030000A8             @ stores all registers, returns r6
 .equ CARTRIDGE,0x03007734              @ which game runs: address of its image

 .equ CORE_TABLE,0x148
 .equ SAVED_BUDGET,0x14C
 .equ INTERRUPT_CHECK,0x159
 .equ REGISTERS,0x15C
 .equ SP_IN_REGISTERS,0x20
 .equ PROGRAM_RAM,0x02015ADC
 .equ BANKS,0x02018AF2                  @ what was written to FFFC-FFFF
 .equ ENGINE_PORT_OUT,0x03000308        @ r0 port, r1 value, r4 context, r6 T states left (0 afterwards if the slice has to end)
 .equ WRITE_SLOW,0x030050EC             @ the engine's function for bank registers and cartridge RAM (r0 address, r1 value)

@ ---- the way in ---------------------------------------------------------------------------------------------------------
@ The first two instructions of the core lead here.  r0 = T states of this slice.  Returns what is left (0 or less).
 .section .text.entry,"ax"
 .global native_entry
 .type native_entry,%function
native_entry:
 push {r4-r11,lr}
 ldr r1,=CARTRIDGE
 ldr r1,[r1]
 ldr r2,=native_games                   @ runtime.c: pairs of image and program, the last one is 0
1: ldr r3,[r2],#8
 cmp r3,r1
 cmpne r3,#0
 bne 1b
 cmp r3,#0
 beq not_translated
 ldr r1,[r2,#-4]                        @ the program, second argument of z80_slice
 ldr r7,=CONTEXT+REGISTERS
 ldr r8,=CONTEXT                        @ machine_gba.h: "context"
 ldr r2,=z80_slice
 mov lr,pc
 bx r2
 pop {r4-r11,lr}
 bx lr
not_translated:                         @ another game: go on in the core
 ldr r4,=CONTEXT
 ldr pc,=CORE_AFTER_ENTRY
 .ltorg

@ ---- helpers, called with BL from the translated code -----------------------------------------------------------------------
@ They only change the registers named here, and r12, which the linker may need for a long way.
 .section .text.core,"ax"
 .thumb
 .align 2

 .global z80_write_byte
 .thumb_func
z80_write_byte:                         @ r0 = address, r1 = value.  Changes r2, r3.
 lsrs r2,r0,#14
 cmp r2,#3
 bne write_slow                         @ banks, cartridge memory
 lsls r2,r0,#19
 lsrs r2,r2,#19
 ldr r3,=PROGRAM_RAM
 strb r1,[r3,r2]
 adds r2,r0,#4
 lsrs r2,r2,#16
 bne write_slow                         @ FFFC to FFFF: the bank registers get it, too
 bx lr
 .align 2
write_slow:
 bx pc                                  @ on to ARM code, 4 bytes from here; this place has to be a multiple of 4
 nop
 .arm
 push {r12,lr}                          @ r12 only keeps the stack aligned
 ldr r2,=WRITE_SLOW
 mov lr,pc
 bx r2
 pop {r12,lr}
 bx lr
 .ltorg

 .thumb
 .global z80_port_out
 .thumb_func
z80_port_out:                           @ r0 = port, r1 = value: the routine that the core calls for its OUT instructions
 bx pc
 nop
 .arm
 push {r4,lr}
 mov r4,r8
 add r2,r8,#REGISTERS+0x10
 ldmia r2,{r10,r11}                     @ BC, DE; it stores them again before it calls something slow
 ldr r9,[r8,#REGISTERS+0x18]            @ HL
 ldr r12,[r8,#REGISTERS+SP_IN_REGISTERS]
 ldr r2,=ENGINE_PORT_OUT
 mov lr,pc
 bx r2
 pop {r4,lr}
 bx lr
 .ltorg

 .thumb
 .align 2
 .global z80_push
 .thumb_func
z80_push:                               @ r0 = 16 bits.  Changes r1, r2, r3.
 ldrh r1,[r7,#SP_IN_REGISTERS]
 subs r1,r1,#2
 strh r1,[r7,#SP_IN_REGISTERS]
 lsls r1,r1,#19
 lsrs r1,r1,#19
 ldr r3,=PROGRAM_RAM
 adds r1,r1,r3
 lsrs r2,r1,#1
 bcs 1f
 strh r0,[r1]
 bx lr
1: strb r0,[r1]                          @ an odd address
 lsrs r0,r0,#8
 strb r0,[r1,#1]
 bx lr

 .global z80_return
 .thumb_func
z80_return:                             @ -> r0 = place on the stack, with its bank.  Changes r1, r2, r3.
 ldrh r1,[r7,#SP_IN_REGISTERS]
 lsls r3,r1,#19
 lsrs r3,r3,#19
 adds r1,r1,#2
 strh r1,[r7,#SP_IN_REGISTERS]
 ldr r2,=PROGRAM_RAM
 adds r3,r3,r2
 ldrb r0,[r3]
 ldrb r1,[r3,#1]
 lsls r1,r1,#8
 orrs r0,r0,r1
 lsrs r1,r0,#14
 beq 1f                                 @ 0000 to 3FFF always show bank 0
 cmp r1,#3
 beq 1f
 ldr r2,=BANKS+1
 ldrb r2,[r2,r1]
 lsls r2,r2,#16
 orrs r0,r0,r2
1: bx lr
 .align 2
 .ltorg
 .arm

@ ---- functions of the games ----------------------------------------------------------------------------------------------------
@ u32 run_native(Z80Function *function, u32 number): calls a function of a game.
@ void z80_leave(u32 place): goes back there from however many calls, as if the function had returned this place.  That is always
@ possible: the Z80 is complete in memory and r6, and z80_slice finds the way on from any place.
 .thumb
 .align 2
 .global run_native
 .thumb_func
run_native:
 push {r4,r5,lr}
 ldr r2,=state_stack
 mov r3,sp
 str r3,[r2]
 movs r3,r0
 movs r0,r1
 bl via_r3
return_from_native:
 pop {r4,r5}
 pop {r3}
 bx r3
via_r3: bx r3

 .global z80_leave
 .thumb_func
z80_leave:
 ldr r2,=state_stack
 ldr r3,[r2]
 mov sp,r3
 b return_from_native
 .align 2
 .ltorg
 .arm

@ ---- into the core ----------------------------------------------------------------------------------------------------------
@ A step ends when the core wants to begin the next instruction: then it looks into its table, and native code gives it a table
@ whose entries all lead to step_done.

@ s32 core_step(s32 left, const void *core_table): one instruction.  Returns the T states left.
 .global core_step
 .type core_step,%function
core_step:
 push {r4-r11,lr}
 mov r6,r0
 mov r2,r1
begin_instruction:
 ldr r4,=CONTEXT
 ldr r7,[r4,#0x164]
 ldr r8,[r4,#0x168]
 ldr r9,[r4,#0x174]
 ldr r10,[r4,#0x16C]
 ldr r11,[r4,#0x170]
 ldr r5,[r4,#0x178]
 ldr r12,[r4,#0x17C]
 ldr r3,=step_table
 add lr,r4,#0x200
 mov r1,r5,lsr #10
 ldr r1,[r4,r1,lsl #2]
 ldrb r0,[r1,r5]
 add r5,r5,#1
 ldr pc,[r2,r0,lsl #2]

@ s32 core_step_interrupt(s32 left, const void *core_table): one instruction, then the interrupt, as the core does it.
 .global core_step_interrupt
 .type core_step_interrupt,%function
core_step_interrupt:
 push {r4-r11,lr}
 ldr r4,=CONTEXT
 mov r2,r1
 str r0,[r4,#SAVED_BUDGET]
 mov r6,#1
 strb r6,[r4,#INTERRUPT_CHECK]
 b begin_instruction

@ s32 core_run(s32 left): the core as usual, to the end of the slice (or to the next instruction, if step_table is in the record)
 .global core_run
 .type core_run,%function
core_run:
 push {r4-r11,lr}
 ldr r4,=CONTEXT
 ldr pc,=CORE_BEGIN
 .ltorg

step_done:                              @ the core has fetched the next opcode already
 sub r5,r5,#1
 ldr pc,=CORE_LEAVE
 .ltorg

 .section .rodata.step_table,"a"
 .align 2
 .global step_table
step_table:
 .rept 256
 .word step_done
 .endr
