@ hooks_8bit.s - how the Z80 code of Phantasy Star I and Gaiden calls functions in C.
@
@ The Z80 code writes a bank number to FFFFh; the 8-bit engine asks its function at 086CFE88 for the address of that bank.
@ Banks with bit 6 set do not exist in any game image.  Numbers 60h to 7Eh therefore call the C part of the game:
@ ps1_call() or gaiden_call().  Afterwards the "bank" is
@     in Phantasy Star I   ps1_window.asm, the Z80 code of the window
@     in Gaiden            the page of text that gaiden_menu.c has written

 .syntax unified
 .arm

 .equ ENGINE,0x03007734                 @ cartridge image, ?, mask for the banks
 .equ FAST_BANKS,0x02004004             @ banks 0 and 1 run from copies in work RAM
 .equ PS1_IMAGE,0x082D3B80
 .equ GAIDEN_IMAGE,0x09EF2D50

@ Replaces the engine's function in place: 11 words, one instruction more than before.  There is no room for constants, so it
@ uses those of a neighbour (086CF2D0 = ENGINE, 086CF2DC = FAST_BANKS).
 .section .bank8in,"ax"
 .global bank_address
bank_address:                           @ r0 = bank number -> r0 = address
 ldr r1,[pc,#(0x086CF2D0-0x086CFE90)]
 movs r3,r0,lsl #25
 bmi special_bank
 ldr r3,[pc,#(0x086CF2DC-0x086CFE9C)]
 ldmia r1,{r1,r2,r12}
 and r12,r12,r0,lsl #14
 add r0,r1,r12
 cmp r12,#0x8000
 addlo r0,r3,r12
 bx lr
 nop

 .section .text.bank8,"ax"
 .align 2
 .global special_bank
special_bank:
 ldr r1,=ENGINE
 ldr r2,[r1]                            @ which game is running?
 sub r12,r0,#0x60
 cmp r12,#0x1F
 bhs ordinary_bank
 ldr r3,=PS1_IMAGE
 cmp r2,r3
 bne 1f
 cmp r0,#0x7E                           @ 7Eh only shows the window code
 beq ps1_window
 push {r3,lr}
 ldr r3,=ps1_call
 mov lr,pc
 bx r3
 pop {r3,lr}
ps1_window:
 ldr r0,=window_code
 bx lr

1: ldr r3,=GAIDEN_IMAGE
 cmp r2,r3
 bne ordinary_bank
 push {r3,lr}
 ldr r3,=gaiden_call                    @ returns the address of its page
 mov lr,pc
 bx r3
 pop {r3,lr}
 bx lr

ordinary_bank:                          @ as the engine does it
 ldr r1,[r1,#8]
 and r1,r1,r0,lsl #14
 add r0,r2,r1
 cmp r1,#0x8000
 ldrlo r3,=FAST_BANKS
 addlo r0,r3,r1
 bx lr
 .ltorg

 .align 2
window_code:
 .incbin "ps1_window.bin"
 .align 2
