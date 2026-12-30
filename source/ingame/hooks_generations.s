@ hooks_generations.s - the places that only a build with Script: Generations and Improved changes.  As in hooks_ps2_ps3.s.

 .syntax unified
 .thumb
 .section .near,"ax"
 .align 2

@ PSIII 080E2236, a text begins.  r0 = its distance from the first text, r1 = the first text.  The routine at 08263690, which the
@ collection calls here, looks after the option NAMES and returns r4 = the text, r0 = r4 - 1.  With another script it is not asked.
 .global ps3_text_hook
 .thumb_func
ps3_text_hook:
 push {r1-r3,r5-r7,lr}
 subs r4,r1,r0
 push {r0,r1}
 mov r5,ip
 movs r0,r4
 ldr r3,=ps3_text                       @ another text, or 0
 bl 9f
 mov ip,r5
 cmp r0,#0
 beq 1f
 movs r4,r0
 subs r0,#1
 add sp,#8
 pop {r1-r3,r5-r7,pc}
1: pop {r0,r1}
 ldr r3,=0x08263691
 bl 9f
 pop {r1-r3,r5-r7,pc}
9: bx r3
 .ltorg

 .ltorg
 .section .menu_1,"ax"
 .align 2

@ Phantasy Star I, 0807CA04 and 086DAA50 had the address 08C44000, 08C400A4 had 08C445B8: how the menu's window looks on the GBA, see
@ lay_out_longer_menu() in install.py.  With the row Talk its lower left corner stands in line 9, or in line 16 when it is spread.
@ The copy writes over lines 15 and 16 of the menu's nine columns; they are kept here meanwhile.
 .equ LINE,0x40
 .equ LINES_KEPT,0x0203D280
 .equ WAS_LONG,0x20                       @ in LINES_KEPT, between the two lines: 0 while the longer menu is on the screen
 .global ps1_layout_hook, ps1_lines_hook, ps1_layout_copies
 .thumb_func
ps1_layout_hook:
 ldr r1,=0x02003A46
 ldrh r1,[r1]
 ldr r2,=0x15F1
 subs r1,r2
 ldr r3,=LINES_KEPT
 ldrh r2,[r3,#WAS_LONG]
 strh r1,[r3,#WAS_LONG]                   @ 0: the longer menu is there
 cmp r1,#0
 beq 1f
 ldr r1,=0x08C44001
 cmp r2,#0
 bne 4f
 ldr r1,ps1_layout_copies                 @ it was there: the copy marks all lines that must be drawn again
 bx r1
1: push {r4,r5,lr}
 ldr r4,=0x02003BC6
 movs r5,r3
 movs r3,#16
2: ldrh r1,[r4,r3]
 strh r1,[r5,r3]
 adds r4,#LINE
 adds r5,#LINE
 ldrh r1,[r4,r3]
 strh r1,[r5,r3]
 subs r4,#LINE
 subs r5,#LINE
 subs r3,#2
 bpl 2b
 ldr r1,ps1_layout_copies
 bl 4f
 movs r3,#16
3: ldrh r1,[r5,r3]
 strh r1,[r4,r3]
 adds r4,#LINE
 adds r5,#LINE
 ldrh r1,[r5,r3]
 strh r1,[r4,r3]
 subs r4,#LINE
 subs r5,#LINE
 subs r3,#2
 bpl 3b
 pop {r4,r5}
 pop {r1}
4: bx r1
 .thumb_func
ps1_lines_hook:
 ldr r1,=0x02003C06
 ldrh r1,[r1]
 ldr r2,=0x15F1
 cmp r1,r2
 beq 1f
 ldr r1,=0x08C445B9
 bx r1
1: ldr r1,ps1_layout_copies+4
 bx r1
 .align 2
ps1_layout_copies:
 .word 0,0                              @ install.py writes the addresses of the copies
 .ltorg
