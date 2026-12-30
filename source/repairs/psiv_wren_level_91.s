@ PSIV, FIXES on: in the original table one skill of Wren falls from 18 uses at level 90 to 8 at level 91 and is 19 at level
@ 92.  The option used to read 18 there; the current level routine had lost it.
 .syntax unified
 .arm
 .section .j11,"ax"
 bl wren91                       @ was ldrb r1,[r1,#1]; LR is free here (saved at entry, last used as scratch above)
 .section .newb,"ax"
wren91:                           @ r1 = row of the level reached
 push {r0,r2,r3,ip,lr}
 ldr r0,=0x0891ECE2              @ Wren, level 91
 cmp r1,r0
 ldrb r1,[r1,#1]
 bne 1f
 push {r1}
 mov r0,#0
 bl OPTGET
 cmp r0,#0
 pop {r1}
 movne r1,#18
1: pop {r0,r2,r3,ip,lr}
 bx lr
