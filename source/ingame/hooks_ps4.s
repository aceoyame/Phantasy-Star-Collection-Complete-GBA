@ hooks_ps4.s - the places where the code of Phantasy Star IV calls the menus.  install.py connects them.
@
@ PSIV is ARM code all through; the functions in C are Thumb code, therefore BX.

 .syntax unified
 .arm
 .section .text.ps4,"ax"
 .align 2

@ 09EED2A0 (runs at 030011F0), the field, once a frame while Chaz stands still: r1 = buttons that were pressed, in the form of the Mega
@ Drive.  Replaces  TST r1,#0x80  (START, which opens the window with SAVE).  ps4_field_buttons() says which button does what.
@ If there is something to offer, START counts as pressed.
 .global ps4_idle_hook
ps4_idle_hook:
 push {r0-r3,ip,lr}
 mov r0,r1
 ldr r3,=ps4_field_buttons
 mov lr,pc
 bx r3
 str r0,[sp,#4]
 ldr r3,=ps4_offer
 mov lr,pc
 bx r3
 cmp r0,#0
 ldrne r1,[sp,#4]
 orrne r1,r1,#0x80
 strne r1,[sp,#4]
 pop {r0-r3,ip,lr}
 tst r1,#0x80
 bx lr

@ 0885BE14, the window with SAVE opens.  With an offer waiting, the older page 08CA96B0 opens instead of the menu 08CA1EB8.
 .global ps4_menu_hook
ps4_menu_hook:
 push {r0-r2,lr}
 ldr r3,=ps4_want
 mov lr,pc
 bx r3
 cmp r0,#0
 pop {r0-r2,lr}
 ldrne pc,=0x08CA96B0
 ldr pc,=0x08CA1EB8

@ 08CA1F8C, the loop of that window reads the pad (stands for BL 08CA976C).  L closes it, as it opened it: the A that L stands
@ for becomes B.  (The window starts to read only when L has been let go.)
 .global ps4_window_pad
ps4_window_pad:
 push {r4,lr}
 ldr r4,=0x08CA976C
 mov lr,pc
 bx r4                             @ r0 = the buttons in the Mega Drive's form
 ldr r1,=0x04000130
 ldrh r1,[r1]
 tst r1,#0x200                     @ L, 0 = held
 biceq r0,r0,#0x40
 orreq r0,r0,#0x10
 pop {r4,lr}
 bx lr
 .ltorg

@ 08868E60 and 08868ED4, a note starts: the vibrato's first swing is half as long as the later ones (install.py,
@ mend_vibrato).  Replaces  STRB r3,[r4,#78] ; r3 = the full number of steps.  lr is free there; no register changes.
 .global ps4_vibrato_first
ps4_vibrato_first:
 mov r3,r3,lsr #1
 strb r3,[r4,#78]
 ldrb r3,[r4,#77]
 bx lr

@ 0885BE58, first choice of that older page.  Replaces  BL 0x08CA96C0 , which always gave 4 = DEBUG
 .global ps4_first_hook
ps4_first_hook:
 ldr r3,=ps4_first
 bx r3

@ 0885BF98, the list of tools opens
 .global ps4_debug_hook
ps4_debug_hook:
 ldr r12,=ps4_debug_list
 bx r12

@ 0885CC98, it comes back after a tool
 .global ps4_back_hook
ps4_back_hook:
 ldr r12,=ps4_debug_back
 bx r12

@ Sound routines of the game, for ps4_travel.c.  They are ARM code; Thumb code comes here first.
 .macro game_sound name, address
 .global \name
 .type \name,%function
\name:
 push {r4,lr}
 ldr r3,=\address
 mov lr,pc
 bx r3
 pop {r4,lr}
 bx lr
 .endm
 game_sound ps4_music_now, 0x08866E94
 game_sound ps4_stop_music, 0x08866BFC
 game_sound ps4_start_music, 0x08866BF8

@ Whatever this game does, it waits for line 160 of each picture in the loop at 08CB0000, and that goes on here.  The game looked for
@ SELECT (the window with CONTINUE and QUIT) only on maps, in menus and in battles; this looks for it always: title, dialogue, scenes.
@ 08C37AB8 reads the buttons, r0 = where from, opens the window if SELECT has just been pressed, and comes back when it is closed.
 .global ps4_wait_hook
ps4_wait_hook:
 push {r0-r3,ip,lr}
 ldr r0,=0x04000130
 mov lr,pc
 ldr pc,=0x08C37AB8
 pop {r0-r3,ip,lr}
 ldr pc,=0x080462AC
 .ltorg

@ The options page begins a new picture (called through a constant of the page).  The description goes in first.
 .global ps4_options_hook
ps4_options_hook:
 push {r0-r3,ip,lr}
 ldr r3,=0x088532FC                     @ the game's own "begin a picture"
 mov lr,pc
 bx r3
 ldr r0,[sp,#0x28]                      @ the page keeps the chosen row in its [sp,#0x10]; six registers lie above it
 ldr r3,=ps4_option_help
 mov lr,pc
 bx r3
 pop {r0-r3,ip,lr}
 bx lr

@ Every scene goes through 0880B1C4 with its number in r0 and on to 0904FF14.  Number 8021h is the ending.
 .global ps4_scene_hook
ps4_scene_hook:
 push {r0-r3,ip,lr}
 ldr r1,=0x8021
 cmp r0,r1
 ldreq r3,=ps4_ending
 moveq lr,pc
 bxeq r3
 pop {r0-r3,ip,lr}
 ldr pc,=0x0904FF14

@ 08843CC4, a technique or a skill cures somebody.  r0 = his state before, r1 = what of it remains, r6 = the effect,
@ r4 = behind his record.  Replaces  AND r0,r0,r1 / STRB r0,[r4,#-6]
 .global ps4_cure_hook
ps4_cure_hook:
 and r2,r0,r1
 strb r2,[r4,#-6]
 push {r0-r3,ip,lr}
 mov r1,r0
 mov r0,r6
 ldr r3,=ps4_cure_restores_values
 mov lr,pc
 bx r3
 cmp r0,#0
 pop {r0-r3,ip,lr}
 ldrne pc,=0x08843CCC                   @ gives back agility and dexterity
 ldr pc,=0x08843D70                     @ next person

@ 08842658, which element has the thing r5 in somebody's hand?  Flags: its kind compared with 5, a shield.
 .global ps4_shield_hook
ps4_shield_hook:
 ldrne pc,=0x0884265C
 push {r0-r3,ip,lr}
 mov r0,r5
 ldr r3,=ps4_shield_adds_element
 mov lr,pc
 bx r3
 cmp r0,#0
 pop {r0-r3,ip,lr}
 ldrne pc,=0x0884265C
 ldr pc,=0x08842684                     @ next hand

@ 08836420, after a battle.  [sp,#40] = its experience, wanted in r3, too; r0 = how many people share it
 .global ps4_experience_hook
ps4_experience_hook:
 push {r0-r2,ip,lr}
 mov r1,r0
 ldr r0,[sp,#60]
 ldr r3,=ps4_pay_experience
 mov lr,pc
 bx r3
 str r0,[sp,#60]
 mov r3,r0
 pop {r0-r2,ip,lr}
 bx lr

@ 09271ECC, a battle has been won.  r0 = enemies, r1 = party, r2 = how many.  Replaces  BL 0x088362D8
 .global ps4_results_hook
ps4_results_hook:
 ldr ip,=ps4_battle_results
 bx ip

@ 08828638, drawing of the wide letters: which picture belongs to letter r2.  The digits come from the set that stands on the
@ same line as the letters; the thin set is eight lines high and hung one line lower.
 .global ps4_letter_hook
ps4_letter_hook:
 sub r6,r2,#0x58
 sub r2,r2,#1
 cmn r6,#0x57
 mvnlo r2,#0
 sub r6,r2,#26
 cmp r6,#10
 addlo r2,r2,#10
 ldr pc,=0x08828648
 .ltorg

@ 087F9930, the plain copy 087F9908 is done: r6 = source, r5 = destination, r4 = bytes.  Stands for its call of
@ 087F99E4, which does nothing.  Called from Thumb code, r0-r3 are free here.
 .thumb
 .global ps4_after_copy
 .thumb_func
ps4_after_copy:
 movs r0,r6
 movs r1,r5
 movs r2,r4
 ldr r3,=ps4_hide_copied
 bx r3
 .ltorg
 .arm

@ 0904DBE0, a frame of an effect goes to sprite memory: r0 = source, r1 = destination, r2 = bytes.  Stands for its call of
@ the copy 0904EB70; ps4_copy_effect() copies and then hides.
 .global ps4_effect_copy_hook
ps4_effect_copy_hook:
 ldr r12,=ps4_copy_effect
 bx r12
 .ltorg

@ 087FF124 (the address that 087FF120 jumps through): r0 = the record of a drawing of a battle move.  The routine at 08AD8220 sets
@ the colour bank of the drawing from the list whose address is at 08AD8478 (10 bytes for one drawing: its number, which colours, four
@ colours).  Entries with bit 7 in their second byte are moves of the enemies: their brightest dots, colour 15, are white in the
@ original, but black in their banks (balls and flashes had a black middle).
 .global ps4_move_colours
ps4_move_colours:
 push {r0,lr}
 ldr r12,=0x08AD8220
 mov lr,pc
 bx r12
 pop {r0,lr}
 ldr r1,=0x088A6358           @ the records: 10 bytes each
 sub r0,r0,r1
 ldr r1,=0x08AD8478
 ldr r1,[r1]
1: ldrb r2,[r1],#10
 cmp r2,#255
 bxeq lr
 add r3,r2,r2,lsl #2
 cmp r0,r3,lsl #1
 bne 1b
 ldrb r2,[r1,#-9]
 tst r2,#0x80
 ldrne r1,=0x050003FE
 ldrne r2,=0x7FFF
 strneh r2,[r1]
 bx lr
 .ltorg

 .arm
 .align 2
 .global ps4_options_menu_hook
ps4_options_menu_hook:
 push {r0-r3,ip,lr}
 ldr r3,=ps4_options_map_choice
 mov lr,pc
 bx r3
 cmp r0,#0
 pop {r0-r3,ip,lr}
 bxeq lr
 @ Original option routine begins 0x864 bytes before return address.
 sub ip,lr,#0x800
 sub ip,ip,#0x64
 bx ip
 .ltorg
