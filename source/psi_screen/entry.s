@ entry.s - Phantasy Star I: the ways from the 8-bit engine of the collection to lines.c

 .cpu arm7tdmi
 .arm
 .text

 .equ SCREEN,0x0203F618                 @ struct Screen of lines.c
 .equ ON_MAP,0
 .equ LINE_OF,4+8                       @ entry of line 0
 .equ MAP_FIRST,16
 .equ SPRITES,0x07000000
 .equ GO_ON_WITH_TABLE,0x0300776C+1     @ 0807FB3C, which runs at this place
 .equ GO_ON_WITH_SPRITE,0x086CFCD4

@ From 0807FD0E: r0 = scroll register, r1 = control registers, r2 = table, r3 = scroll value to the side
 .global set_lines_entry
set_lines_entry:
 bl set_lines
 ldr r0,=GO_ON_WITH_TABLE
 bx r0

@ From 08006F96, for each sprite that may be seen: r6 = its first line, -32 to 191; r7 = number of sprites so far.
@ Back: r6 = first attribute.  r0, r2, r4 are free.
 .global sprite_entry
sprite_entry:
 ldr r4,=SCREEN
 ldrb r2,[r4,#ON_MAP]
 cmp r2,#0
 subne r6,r6,#MAP_FIRST                 @ on a map at full size
 andne r6,r6,#0xFF
 ldrne pc,=GO_ON_WITH_SPRITE

 cmn r6,#8                              @ otherwise 7 instead of 8 lines high
 movlt r6,#-8
 add r4,r4,#LINE_OF
 ldrb r6,[r4,r6]
 sub r6,r6,#1                           @ the GBA leaves the first line of a shrunk sprite empty
 and r6,r6,#0xFF
 orr r6,r6,#0x100                       @ uses the first set of numbers for turning and shrinking:
 cmp r7,#0
 ldrne pc,=GO_ON_WITH_SPRITE
 mov r4,#SPRITES
 mov r2,#0
 strh r2,[r4,#0x0E]
 strh r2,[r4,#0x16]
 mov r2,#0x100
 strh r2,[r4,#0x06]                     @ width as it is
 mov r2,#0x124                          @ height 8/7: all lines of a tile but the fourth
 strh r2,[r4,#0x1E]
 ldr pc,=GO_ON_WITH_SPRITE
 .ltorg
