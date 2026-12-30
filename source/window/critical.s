@ critical.s - from the game's code (ARM) to critical.c
 .syntax unified
 .arm
 .section .text.critical_entry,"ax"
 .align 2
 .global hit_with_flash_entry
hit_with_flash_entry:                   @ as 08844854: r0-r3, and the colours on the stack
 ldr r12,=hit_with_flash
 bx r12
 .ltorg
