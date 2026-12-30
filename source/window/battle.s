@ battle.s - the ways from the game's code into the C files of the battles, and back.  ARM code of the game cannot call Thumb code
@ directly on this processor; it jumps to one of these, which change over with BX.
 .syntax unified
 .cpu arm7tdmi
 .equ SCREEN_W, 240

 .macro to_c entry, routine
 .global \entry
\entry:
 ldr r12,=\routine
 bx r12
 .endm

 .section .text.battle_entries,"ax"
 .arm
 .weak save_behind, restore_behind        @ not there with MIXED_BATTLES, and then nobody comes here for them
 to_c background_copy_entry, background_copy    @ a part of the background, instead of 08AD82B4: r0 = from, r1 = to, r2 = bytes
 to_c draw_enemy_entry, draw_enemy              @ an enemy, instead of 087F2C3C: r0 = place, r1 = kind, many more
 to_c hit_tick_entry, hit_tick                  @ a hit, one frame, instead of 08844854: r0 = enemies, r1 = all?, r2 = who, r3 = time
 to_c change_form_entry, change_form            @ instead of 0884CC68: r0 = party, r1 = count, r2 = enemies, r3 = place, [sp] = skill
 to_c take_shape_entry, take_shape              @ instead of 08830E00: r0 = party, r1 = count, r2 = enemies
 to_c arm_save_behind, save_behind
 to_c arm_restore_behind, restore_behind

@ ---- an enemy has died: r8 = members of the party, r10 = enemies, [sp,#56] = party.  Inside of 08839258, then to its end ----
 .global wide_death_entry
wide_death_entry:
 ldr r1,=0x0202401F                     @ the kind of the one that has died, or 255
 ldrb r3,[r1]
 mov r2,#255
 strb r2,[r1]
 ldr r0,[sp,#56]
 mov r1,r8
 mov r2,r10
 ldr r12,=wide_enemy_dies
 mov lr,pc
 bx r12
 ldr pc,=0x08839CAC
 .ltorg

@ ---- is an enemy inside of the part that is to be drawn?  Inside of 088057D8 ----
@ results for the game: r4 = left edge, r1 = right edge in our picture.  All of it: draw_enemy() cuts them itself
 .global enemy_columns_entry
enemy_columns_entry:
 mov r4,#0
 mov r1,#SCREEN_W
 ldr pc,=0x08805820
 .ltorg

@ ---- the time of a vanishing enemy, r9.  The original counts two in each picture; the game counted more, because its pictures took longer ----
 .global arm_next_step
arm_next_step:
 add r9,r9,#2
 bx lr

@ ---- the colours of a new fight: the game's routine for the window colours, then ours ----
 .global battle_colours_entry
battle_colours_entry:
 push {r4,lr}
 mov lr,pc
 ldr pc,=0x088284FC
 pop {r4,lr}
 ldr r12,=battle_colours
 bx r12
 .ltorg

@ ---- the game fades the colours of the screen; instead of the first two instructions of 088F6D00 ----
 .global fade_entry
fade_entry:
 push {r0-r3,r12,lr}
 ldr r12,=stop_waves
 mov lr,pc
 bx r12
 pop {r0-r3,r12,lr}
 push {r4-r8,r10,fp,lr}              @ E92D4DF0, exactly: the game takes these back at 088F6DC0 (r9 for r10 lost the party)
 add fp,sp,#24
 ldr pc,=0x088F6D08
 .ltorg

@ ---- between two pictures; instead of the first two instructions of 088F8248, which makes some enemies glow ----
@ In place of the game's routine that unpacks a whole battlefield (r0) into the page or behind it (r1: the page or 0), with
@ the colour numbers translated by r2.  In a fight it gets ours: packed_picture() in battle_background.c.  Returns 1: done.
 .global packed_picture_entry
packed_picture_entry:
 push {r0-r3,r12,lr}
 ldr r12,=0x08BA815C                    @ the first battlefield, behind the page: in the fights with Zio the game has a
 cmp r0,r12                             @ picture of its own for this, and its test says so.  It changes only r12 and flags.
 cmpeq r1,#0
 bne 1f
 ldr r12,=0x095F9A2C
 mov lr,pc
 bx r12
 bne 2f
1: ldr r12,=packed_picture
 mov lr,pc
 bx r12
 cmp r0,#0
 pop {r0-r3,r12,lr}
 movne r0,#1
 bxne lr
 ldr pc,=0x095F9AD0
2: pop {r0-r3,r12,lr}
 ldr pc,=0x095F9AD0
 .ltorg

 .global picture_entry
picture_entry:
 ldr r3,=0x02002C70
 ldr r0,[r3]
 ldr r1,=0x47574F4C                     @ the game writes this word when a fight begins
 cmp r0,r1
 bne 1f
 push {r3,r12,lr}
 ldr r12,=show_colours
 mov lr,pc
 bx r12
 pop {r3,r12,lr}
1: ldr r0,[r3]
 ldr pc,=0x088F8250
 .ltorg

@ ---- the waves of the last battle: an interrupt.  The processor's own program has saved r0-r3, r12 and lr ----
 .global wave_interrupt
wave_interrupt:
 mov r3,#0x04000000
 ldr r2,[r3,#0x200]                     @ which interrupts are wanted, and in the upper half which ones are there
 and r2,r2,r2,lsr #16
 tst r2,#1                              @ the picture is finished
 beq 1f
 add r3,r3,#0xB0                        @ DMA 0: from, to, how much and how
 mov r2,#0
 str r2,[r3,#8]
 ldr r0,=0x0203DB00                     @ WAVE_TABLE in battle_last.c
 ldr r1,=0x05000060                     @ colours 30 to 47
 ldr r2,=0x8400000C                     @ now: 12 words, two colours in each: the first line
 stmia r3,{r0,r1,r2}
 mov r0,r0
 mov r0,r0
 ldr r0,=0x0203DB30                     @ then after each line the next ones, always to the same place
 ldr r2,=0xA660000C
 stmia r3,{r0,r1,r2}
1: ldr r3,=0x0203601C                   @ FIGHT->handler
 mov r0,#0x04000000                     @ the game's handler expects it there
 ldr pc,[r3]
 .ltorg

@ ---- some enemies have colours that glow; the game does it after each picture, in an interrupt.  Inside of 088F8248 ----
@ r1 = record of the enemy, r2 = 1 if he has the second line of colours.
@ Results: his line of colours at r4 = BG, r5 = the game's copy of it, r6 = sprites
 .global glow_entry
glow_entry:
 ldr r4,=0x05000180                     @ line C0 or D0
 add r4,r4,r2,lsl #5
 add r6,r4,#512
 ldr r3,=0x02024044
 ldr r3,[r3]
 sub r3,r1,r3                           @ 62 for each place
 mov r5,#0
1: subs r3,r3,#62
 addpl r5,r5,#1
 bpl 1b
 cmp r5,#4
 bhs 2f
 ldr r3,=0x02036008                     @ FIGHT->flashing
 ldr r3,[r3]
 lsr r3,r3,r5
 tst r3,#1                              @ he is white just now: line C0 or D0, which he gets back afterwards
 bne 2f
 ldr r4,=0xF0403010                     @ ENEMY_LINE in battle.h
 lsl r5,r5,#3
 lsr r4,r4,r5
 and r4,r4,#0xFF
 lsl r4,r4,#1
 add r4,r4,#0x05000000
2: ldr r5,=0x02023400-0x05000000
 add r5,r5,r4
 ldr pc,=0x088F82CC
 .ltorg

@ ---- the sum of many words, and of all sums on the way: r0 = from, r1 = how many, a multiple of 4 ----
 .thumb
 .thumb_func
 .global sum_of_words
sum_of_words:
 push {r4-r7}
 movs r2,#0
 movs r3,#0
1: ldmia r0!,{r4-r7}
 adds r2,r2,r4
 adds r3,r3,r2
 adds r2,r2,r5
 adds r3,r3,r2
 adds r2,r2,r6
 adds r3,r3,r2
 adds r2,r2,r7
 adds r3,r3,r2
 subs r1,r1,#4
 bne 1b
 lsls r0,r2,#7
 eors r0,r3
 pop {r4-r7}
 bx lr

@ ---- the game's status window; it begins with the instructions where our jump stands now ----
 .thumb_func
 .global old_status_window               @ r0 = party, r1 = how many, r2 = who is red; instead of 0883D304
old_status_window:
 push {r4,r5,r6,r7,lr}
 add r7,sp,#12
 sub sp,#76
 str r0,[sp,#56]
 ldr r3,=0x0883D30D
 bx r3
 .align 2
 .ltorg

@ ---- vehicles, which our draw_party_member() leaves to the game's routine; it begins with the instructions where our jump stands now ----
 .thumb
 .thumb_func
 .global old_party_member                @ r0 = place, r1 = who; instead of 0883D09C
old_party_member:
 push {r4,r5,r6,r7,lr}
 add r7,sp,#12
 sub sp,#44
 movs r5,r1
 ldr r3,=0x0883D0A5
 bx r3
 .align 2
 .ltorg

@ ---- where Paladin Blow stands ----
@ The release puts every combination attack that aims at an enemy at the middle of the enemies.  In the original Chaz stands lower in this one, where
@ somebody strikes: 41 lines further down.  The game's routine (087FB47C) says where the targets are; r5 is the record of the combination that runs.
 .thumb
 .thumb_func
 .global combination_places              @ r0-r3 and one word on the stack (where the five heights go), as 087FB47C
combination_places:
 push {r4,r6,r7,lr}
 ldr r6,[sp,#16]
 sub sp,#8
 str r6,[sp]
 ldr r4,=0x087FB47D
 bl 3f
 add sp,#8
 ldr r1,=0x088A199A                     @ Paladin Blow
 cmp r5,r1
 bne 2f
 movs r2,#16
1: ldr r1,[r6,r2]
 adds r1,#41
 str r1,[r6,r2]
 subs r2,#4
 bpl 1b
2: pop {r4,r6,r7}
 pop {r1}
 bx r1
3: bx r4
 .align 2
 .ltorg

@ ---- IV-02: ally target cursor starts on the leftmost ally (all 3 callers of 08832B04) ----
@ Matches Battle_AllyCursorPosIndex in PS4: r1 = party count (1 -> slot 0, 2/3 -> slot 1, 4/5 -> slot 3).
 .arm
 .align 2
 .global ally_cursor_start_entry
ally_cursor_start_entry:
 mov r2,#0
 cmp r1,#2
 movge r2,#1
 cmp r1,#4
 movge r2,#3
 ldr pc,=0x08CB0774
 .ltorg

@ ---- Hide offscreen battle effect sprites before 9-bit OAM X wrap (fixes Alys/Kyra slasher triple-pass on STAGE26) ----
@ Hooked at 0x08844610: r1 = signed left edge X, r3 = sprite width in pixels.
 .arm
 .align 2
 .global clip_arm_effect_x
clip_arm_effect_x:
 cmp r1,#240
 bge 1f
 cmn r1,r3
 ble 1f
 mov r2,#255
 ldr pc,=0x08844614
1:
 ldr pc,=0x0884454C
 .ltorg
