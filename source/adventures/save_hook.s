@ save_hook.s - lets the save menu look at the buttons first.
@
@ The main loop of the adventures (086E2978) hands the pressed buttons to the game with BL 0x08C33C80, r0 = buttons.  saves.py
@ sends this call here.

 .arm
 .syntax unified
 .section .hook,"ax"
 .global save_hook
save_hook:
 push {r1-r4,r12,lr}
 ldr r12,=menu_input
 mov lr,pc
 bx r12
 pop {r1-r4,r12,lr}
 ldr pc,=0x08C33C80
 .ltorg
