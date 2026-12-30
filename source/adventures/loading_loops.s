@ loading_loops.s - finds out whether one of the loops of loading_loops.c is wanted.
@
@ The 68000 programs were translated in groups of routines.  The dispatcher calls the function of a group with r0 = number of
@ the routine and r1 = high byte.  These two filters stand in front of groups 1 and 2 (table at 08728150).

 .arm
 .syntax unified
 .section .text.first,"ax"

 .global ta_grp1
ta_grp1:
 cmp r0,#0x3E4
 ldreq r2,=clear_sound_memory
 bxeq r2
 sub r2,r0,#0x3A0
 cmp r2,#1                              @ 3A0 or 3A1
 ldreq r2,=copy_to_sound_memory
 ldrne r2,=0x086EAD31                   @ the translated group 1
 bx r2

 .global ta_grp2
ta_grp2:
 sub r2,r0,#0x4F0
 cmp r2,#0x0B
 ldreq r2,=decode_graphics
 ldrne r2,=0x086EDAF5                   @ the translated group 2
 bx r2
 .ltorg
