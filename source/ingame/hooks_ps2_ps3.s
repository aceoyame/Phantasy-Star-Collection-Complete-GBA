@ hooks_ps2_ps3.s - the places where the code of Phantasy Star II and III calls the menus.
@
@ install.py writes a call (BL) over two instructions of the game.  Each hook first does what these two did, then calls a
@ function in C.  Registers and flags have to be as the game expects them, therefore everything else is saved.  ip (r12) is
@ kept in a low register, because the C functions may change it.
@
@ The hooks stand near the code of the games (section .near, see link.ld): a Thumb call reaches only 4 MB.

 .syntax unified
 .thumb
 .section .near,"ax"
 .align 2

 .equ TEXT_NUMBER,0x0203D3E8            @ read by ps2_nei.c
 .equ REGISTERS_68000,0x03004000        @ PSII and PSIII keep the registers of the original processor here

@ PSII 083A7992, pause check, once a frame in every part of the game.  Replaces  ANDS r7,r0 / CMP r7,#0
 .global ps2_start_hook
 .thumb_func
ps2_start_hook:
 ands r7,r0                             @ r7 = START was pressed
 push {r0-r6,lr}
 mov r4,ip
 movs r0,r7
 ldr r3,=ps2_frame
 bl call_r3
 mov ip,r4
 movs r7,r0                             @ the game's BNE uses these flags
 pop {r0-r6,pc}

@ PSIII 0808612E, the same.  Replaces  LDR r0,[r3,#4] / ANDS r0,r4 ; CMP r0,#0 follows
 .global ps3_start_hook
 .thumb_func
ps3_start_hook:
 ldr r0,[r3,#4]
 ands r0,r4
 push {r1-r7,lr}
 mov r4,ip
 ldr r3,=ps3_frame
 bl call_r3
 mov ip,r4
 pop {r1-r7,pc}

call_r3:
 bx r3

@ PSIII 080B34D4, the enemies of a battle are filled in.  Replaces  LDR r0,[r4,#0x38] / ADDS r6,r0,#0
 .global ps3_enemies_hook
 .thumb_func
ps3_enemies_hook:
 mov r6,lr                              @ r6 is set again at the end
 push {r1-r7}
 mov r5,ip
 ldr r3,=ps3_enemies
 bl call_r3
 mov ip,r5
 pop {r1-r7}
 mov lr,r6
 ldr r0,[r4,#0x38]
 movs r6,r0
 bx lr

@ PSII 083BB3AE, a text starts, r4 = address of its number.  Replaces  LDRH r0,[r4] / STRH r0,[r4,#4]
 .global ps2_text_number_hook
 .thumb_func
ps2_text_number_hook:
 ldrh r0,[r4]
 strh r0,[r4,#4]
 push {r1}
 ldr r1,=TEXT_NUMBER
 strh r0,[r1]
 pop {r1}
 bx lr

@ PSII 083BB47A, the address of that text is known, [r6,#0x24].  Replaces  LDR r0,=0x020039F7 / STR r0,[r6,#0x30]
 .global ps2_text_address_hook
 .thumb_func
ps2_text_address_hook:
 push {r1-r4,lr}
 mov r4,ip
 ldr r0,[r6,#0x24]
 ldr r3,=ps2_text                       @ another text, or 0
 bl call_r3
 mov ip,r4
 cmp r0,#0
 beq 1f
 str r0,[r6,#0x24]
1: ldr r0,=0x020039F7
 str r0,[r6,#0x30]
 pop {r1-r4,pc}

@ PSII 083C530A, a window opens: r1 = the table of windows, r0 = 8 times the number.  Replaces  SUBS r3,r1,r0 / STR r3,[r5,#0x24]
 .global ps2_window_hook
 .thumb_func
ps2_window_hook:
 push {r0-r2,r4,lr}
 mov r4,ip
 lsrs r2,r0,#3
 subs r0,r1,r0
 movs r1,r2
 ldr r3,=ps2_window                     @ another record, or the same
 bl call_r3
 mov ip,r4
 movs r3,r0
 str r3,[r5,#0x24]
 pop {r0-r2,r4,pc}

@ PSII, instead of 083B5A00 in the table at 083B57B0: once a frame while the game's own menu is open.  r0 is not used there.
 .global ps2_menu_hook
 .thumb_func
ps2_menu_hook:
 push {r0-r7}
 mov r4,ip
 ldr r3,=ps2_menu_waits
 bl call_r3
 mov ip,r4
 pop {r0-r7}
 ldr r0,=0x083B5A00
 mov pc,r0

@ PSII 083C6C32, the party is put together at home.  Replaces  LDR r4,=0x020038C8 / LDRB r5,[r4]  (Climatrol is over)
 .global ps2_home_hook
 .thumb_func
ps2_home_hook:
 push {r0-r3,lr}
 mov r4,ip
 ldr r3,=ps2_home
 bl call_r3
 mov ip,r4
 movs r5,r0
 ldr r4,=0x020038C8
 pop {r0-r3,pc}

@ PSII 083B2C08, a new game is going to compute the first values of its people.  Replaces  MOVS r0,#0 / STR r0,[r2,#12]
 .global ps2_new_party_hook
 .thumb_func
ps2_new_party_hook:
 movs r0,#0
 str r0,[r2,#12]
 push {r0-r4,lr}
 mov r4,ip
 ldr r3,=ps2_new_party
 bl call_r3
 mov ip,r4
 pop {r0-r4,pc}

@ PSII 083BFD60, the ending starts.  Replaces  ADDS r6,#1 / STRH r6,[r0]
 .global ps2_ending_hook
 .thumb_func
ps2_ending_hook:
 adds r6,#1
 strh r6,[r0]
 push {r0-r4,lr}
 mov r4,ip
 ldr r3,=ps2_ending
 bl call_r3
 mov ip,r4
 pop {r0-r4,pc}

@ PSII 083A3EC0, the screen is black after Shir's page.  Replaces  LDR r1,=0x03004000 / MOVS r0,#0x4A
 .global ps2_last_page_hook
 .thumb_func
ps2_last_page_hook:
 push {r2-r4,lr}
 mov r4,ip
 ldr r3,=ps2_page
 bl call_r3
 mov ip,r4
 ldr r1,=REGISTERS_68000
 movs r0,#0x4A
 pop {r2-r4,pc}

@ PSIII 08089DB8, the ending starts.  Replaces  LDR r4,=0xD080 / B 0x0808A30C : the hook returns to the place of the branch
 .global ps3_ending_hook
 .thumb_func
ps3_ending_hook:
 push {r0-r3,lr}
 mov r4,ip
 ldr r3,=ps3_ending
 bl call_r3
 mov ip,r4
 ldr r4,=0x0808A30D
 str r4,[sp,#16]                        @ takes the place of lr on the stack
 ldr r4,=0xD080
 pop {r0-r3,pc}
 .ltorg

@ PSIII runs an ARM copy of its pause check from fast memory (03006E58, loaded from 08C4AD64).
@ Replaces  LDR r0,[r3,#4] / ANDS r0,r0,r4 ; the compare that follows is done here as well
 .arm
 .align 2
 .global ps3_start_hook_arm
ps3_start_hook_arm:
 ldr r0,[r3,#4]
 ands r0,r0,r4
 push {r1-r7,ip,lr}
 ldr r1,=ps3_frame
 mov lr,pc
 bx r1
 pop {r1-r7,ip,lr}
 cmp r0,#0
 ldr pc,=0x03006E60
 .ltorg
