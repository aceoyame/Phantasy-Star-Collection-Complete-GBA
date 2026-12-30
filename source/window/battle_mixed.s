@ battle_mixed.s - only with MIXED_BATTLES (battle.h): the ways from the game's code to ours, where a fight may also belong to the game.
@ Each one looks at WHOSE_FIGHT.  In our fights it goes to the C file, in the others it does the instructions that mixed.py has written
@ over and goes on behind them.  The entries of battle.s that do not ask are only used where the enemy is always one of ours.
 .syntax unified
 .cpu arm7tdmi
 .equ WHOSE_FIGHT, 0x0203ABFC
 .equ OUR_FIGHT, 0x5E000000

 .section .text.battle_mixed,"ax"
 .arm

@ changes r12 and the flags: at the beginning of a routine nobody needs them
 .macro if_not_ours label
 ldr r12,=WHOSE_FIGHT
 ldr r12,[r12]
 cmp r12,#OUR_FIGHT
 bne \label
 .endm

 .macro to_ours routine
 ldr r12,=\routine
 bx r12
 .endm

@ ---- whole routines of the game, ARM ----
 .global mixed_draw_enemy
mixed_draw_enemy:                       @ 087F2C3C
 if_not_ours 1f
 to_ours draw_enemy
1: cmp r1,#0x86
 cmpne r1,#0x87
 ldr pc,=0x087F2C44

 .global mixed_hit_tick
mixed_hit_tick:                         @ 08844854
 if_not_ours 1f
 to_ours hit_tick
1: push {r4-r11,lr}
 add r11,sp,#28
 ldr pc,=0x0884485C

 .global mixed_enemy_area
mixed_enemy_area:                       @ instead of 08CB71C8, which looks at lr
 if_not_ours 1f
 to_ours enemy_area
1: ldr pc,=0x08CB71C8

 .global mixed_change_form
mixed_change_form:                      @ instead of 08045C24
 if_not_ours 1f
 to_ours change_form
1: ldr pc,=0x08045C24

 .global mixed_take_shape
mixed_take_shape:                       @ instead of 08045C00
 if_not_ours 1f
 to_ours take_shape
1: ldr pc,=0x08045C00

 .ltorg

@ ---- whole routines of the game, Thumb.  Their first eight bytes jump here; what these did, then on behind them ----
 .global mixed_redraw_enemies
mixed_redraw_enemies:                   @ 0884C334
 if_not_ours 1f
 to_ours redraw_enemies
1: push {r4-r7,lr}
 add r7,sp,#12
 sub sp,sp,#84
 str r0,[sp,#44]
 ldr r12,=0x0884C33C + 1
 bx r12

 .global mixed_redraw_party
mixed_redraw_party:                     @ 08C491FC
 if_not_ours 1f
 to_ours redraw_party
1: push {r4-r7,lr}
 add r7,sp,#12
 sub sp,sp,#84
 str r0,[sp,#44]
 ldr r12,=0x08C49204 + 1
 bx r12

 .global mixed_enemy_colours
mixed_enemy_colours:                    @ 08835400
 if_not_ours 1f
 to_ours enemy_colours
1: push {r7,lr}
 mov r7,sp
 cmp r1,#0x98
 ldrhi r12,=0x08835420 + 1
 ldrls r12,=0x08835408 + 1
 bx r12

 .global mixed_party_member
mixed_party_member:                     @ 0883D09C
 if_not_ours 1f
 to_ours draw_party_member
1: ldr r12,=old_party_member            @ battle.s
 bx r12

 .global mixed_status_window
mixed_status_window:                    @ 0883D304
 if_not_ours 1f
 to_ours status_window
1: ldr r12,=old_status_window           @ battle.s
 bx r12
 .ltorg

@ ---- places inside of a routine ----
 .global mixed_enemy_columns
mixed_enemy_columns:                    @ 088057D8; all registers but r3 may be needed
 push {r3}
 ldr r3,=WHOSE_FIGHT
 ldr r3,[r3]
 cmp r3,#OUR_FIGHT
 pop {r3}
 beq enemy_columns_entry                @ battle.s
 cmp r6,#1
 ldrlt pc,=0x088057FC
 ldr pc,=0x088057E0

 .global mixed_death
mixed_death:                            @ 08839B84
 if_not_ours 1f
 b wide_death_entry                     @ battle.s
1: mov lr,pc
 ldr pc,=0x08CAF96C
 ldr pc,=0x08839B8C

 .global mixed_glow
mixed_glow:                             @ 088F82B8; r3 is free
 ldr r3,=WHOSE_FIGHT
 ldr r3,[r3]
 cmp r3,#OUR_FIGHT
 beq glow_entry                         @ battle.s
 ldr r4,=0x05000180
 ldr r5,=0x02023580
 ldr pc,=0x088F82C0

@ The game keeps whole pictures of small enemies in the picture memory behind the page.  In our fights the battlefield stands there.
 .global mixed_stored_enemy
mixed_stored_enemy:                     @ BL at 0883884C
 if_not_ours 1f
 ldr pc,=0x088037B4                     @ draws only what is not in that store
1: ldr pc,=0x08CBA850

 .global mixed_store_enemy
mixed_store_enemy:                      @ BL at 08838850
 if_not_ours 1f
 mov r4,r0
 bx lr
1: ldr pc,=0x08CBA8A8

@ how fast a defeated enemy vanishes: battle.s, arm_next_step
 .global mixed_next_step
mixed_next_step:                        @ BL at 08839E40
 if_not_ours 1f
 add r9,r9,#2
 bx lr
1: ldr pc,=0x08C80A00
 .ltorg
