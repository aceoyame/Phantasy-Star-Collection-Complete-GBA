@ PSIV, NAMES on: Demi, Wren and Raja are called Freyna, Forren and Su Raja.  The character records hold five letters, so
@ these three are translated while drawing.  Two list routines still drew the English names (member lists of ITEM, TECH,
@ SKILL, EQUIP and LOOK, and the STATUS window).  In the lists a six-letter name also uses the empty column after the
@ bullet; all names of the list move with it so that they stay aligned.
 .syntax unified
 .arm
 .set wide,0x09250f10            @ r0 = member -> 1 when NAMES is on and the member is one of the three
 .section .j4,"ax"
 b nameA                         @ 0x08CA3F54, was mov r3,#0x2000000
 .section .j5,"ax"
 b nameB                         @ 0x08CC4F38, was add r5,r9,r2,lsl #7
 .section .j6,"ax"
 b nameC                         @ 0x08CBDC20, whole routine: EQUIP title and its member list
 .section .j7,"ax"
 b nameD                         @ 0x08CCFFA4, was add r2,r1,r2,lsl #7: member list and contents of MACRO
 .section .j8,"ax"
 bl colicon                      @ 0x08CCEB74, was mov r0,#0x17: MACRO contents, icon after the name
 .section .j9,"ax"
 bl coltext                      @ 0x08CCEBF4, was mov r0,#0x1A: technique, skill or item after the icon
 .section .j10,"ax"
 bl colname                      @ 0x08CCF260, was mov r0,#5: MACRO member list
 .section .newa,"ax"
nameA:                            @ r0 column, r1 row, r2 = 0xF500+0x80*member
 push {r0-r3,lr}
 bl anywide
 cmp r0,#0
 beq 2f
 ldr r3,[sp,#16]
 ldr r1,=0x08CA032C              @ the STATUS window has room: no shift there
 ldr r0,[sp]
 cmp r3,r1
 subne r0,r0,#1
 str r0,[sp]
 ldr r0,[sp,#8]
 sub r0,r0,#0xF500
 lsr r0,r0,#7
 bl nameptr
 sub r0,r0,#0x02000000           @ the routine adds it again
 str r0,[sp,#8]
2: pop {r0-r3,lr}
 mov r3,#0x2000000
 b 0x08CA3F58
nameB:                            @ r2 member, r6 row in the tile map, r9 = party list
 push {r0-r4,ip,lr}
 bl anywide
 cmp r0,#0
 beq 4f
 ldr r4,[sp,#8]
 mov r0,r4
 bl nameptr
 mov r3,r0
 sub r2,r6,#0xC
 mov r1,#6
1: ldrb r0,[r3],#1
 cmp r0,#0xFD
 bhi 3f
 sub r0,r0,#0x3980
 strh r0,[r2],#2
 subs r1,r1,#1
 bne 1b
3: pop {r0-r4,ip,lr}
 b 0x08CC4F0C
4: pop {r0-r4,ip,lr}
 add r5,r9,r2,lsl #7
 b 0x08CC4F3C
nameC:                            @ r0 column, r1 row, r2 member
 push {r0-r2,r4,r5,lr}
 bl anywide
 cmp r0,#0
 ldrne r3,[sp,#20]
 ldrne r1,=0x08CBC410            @ the title under the window has room: no shift there
 cmpne r3,r1
 pop {r1,r2,r4}
 subne r1,r1,#1
 ldr r5,=0x02022000
 add r5,r5,r2,lsl #7
 add r5,r5,r1,lsl #1
 mov r0,r4
 bl nameptr
 mov r1,#6
1: ldrb r2,[r0],#1
 cmp r2,#0xFD
 bhi 2f
 sub r2,r2,#0x3980
 strh r2,[r5],#2
 subs r1,r1,#1
 bne 1b
2: pop {r4,r5,lr}
 bx lr
nameD:                            @ r2 member -> r2 = first letter; r9 = place in the picture buffer (6 dots a letter)
 push {r0,r1,r3,ip,lr}
 mov r0,r2
 bl nameptr
 mov r2,r0
 pop {r0,r1,r3,ip,lr}
 b 0x08CCFFA8
colicon:                          @ one column further right while NAMES is on (the window has one to spare)
 push {r1-r3,lr}
 mov r0,#6
 bl wide
 add r0,r0,#0x17
 pop {r1-r3,lr}
 bx lr
coltext:
 push {r1-r3,lr}
 mov r0,#6
 bl wide
 add r0,r0,#0x1A
 pop {r1-r3,lr}
 bx lr
colname:                          @ same shift as in the other member lists
 push {r1-r3,lr}
 bl anywide
 rsb r0,r0,#5
 pop {r1-r3,lr}
 bx lr
nameptr:                          @ r0 member -> r0 = its name
 push {r4,lr}
 mov r4,r0
 bl wide
 cmp r0,#0
 ldr r0,=names-0x30
 add r0,r0,r4,lsl #3
 ldreq r0,=0x0200F500
 addeq r0,r0,r4,lsl #7
 pop {r4,lr}
 bx lr
anywide:                          @ is one of the three in the party (and NAMES on)?
 push {r4,r5,lr}
 ldr r4,=0x0200F40A
 mov r5,#5
1: ldrb r0,[r4],#1
 bl wide
 cmp r0,#0
 bne 2f
 subs r5,r5,#1
 bne 1b
2: pop {r4,r5,lr}
 bx lr
 .ltorg
 .align 2
names: .byte 0x06,0x4A,0x3D,0x51,0x46,0x39,0xFE,0     @ Freyna
 .byte 0x06,0x47,0x4A,0x4A,0x3D,0x46,0xFE,0           @ Forren
 .byte 0x13,0x4D,0x12,0x39,0x42,0x39,0xFE,0           @ SuRaja
