@ battle_igglanova.s - only with IGGLANOVA_TOO: the number of the battlefield in Igglanova's story fights, see battle.c.
 .syntax unified
 .cpu arm7tdmi
 .section .text.battle_igglanova,"ax"
 .arm
 .global battlefield_number_entry
battlefield_number_entry:               @ instead of 090502A0; r12 and the flags are free
 ldr r0,=0x0203ABF4                     @ FIGHT_NUMBER: NUMBER_IS_THERE | number.  Outside of a fight anything may stand there,
 ldr r0,[r0]                            @ but nobody asks then
 and r12,r0,#0xFF000000
 cmp r12,#0x5E000000
 andeq r0,r0,#0xFF
 bxeq lr
 ldr pc,=0x090502A0
 .ltorg
