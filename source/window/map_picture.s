@ map_picture.s - the ways from the game's code (ARM) to map_picture.c, story_background.c, show_page.c and faces.c

 .syntax unified
 .arm
 .section .text.map_entry,"ax"
 .align 2

@ Inside of it, at 08852260: the colours are ready, r9 = x, r8 = y.  Replaces  AND r0,r9,#1  and  AND r2,r9,#7
 .global map_picture_entry
map_picture_entry:
 tst r9,#3
 bne 1f                                 @ between two walking steps: the game's own way, which can show any place
 mov r0,r9
 mov r1,r8
 ldr r12,=draw_map
 mov lr,pc
 bx r12
 mov r4,#0x02000000                     @ as the game's loop leaves it
 orr r4,r4,#0x00010000
 ldr pc,=0x08CA95F8                     @ people, effects
1: and r0,r9,#1
 and r2,r9,#7
 ldr pc,=0x08852268
 .ltorg

@ 0882522C, for the pictures of the story: r0 = 0 a picture opens, 1 the last one closes, 2 all close; r1 = its number.  Goes on as before.
 .global story_page_entry
story_page_entry:
 cmp r0,#0
 bne 1f
 push {r0-r3,r12,lr}
 ldr r12,=story_begins
 mov lr,pc
 bx r12
 pop {r0-r3,r12,lr}
1: ldr pc,=0x08AD83F0
 .ltorg

@ 0882637C: r0 = number of the face
 .global load_face_entry
load_face_entry:
 ldr r12,=load_face
 bx r12

@ Inside of 08826B14, at 08826CE8: the sprites 124 to 127 are the face; r2 + 128 is where they stand.  Then on to YES/NO.
 .global face_sprites_entry
face_sprites_entry:
 adr r0,2f
 add r1,r2,#128
 mov r3,#16
1: ldrh r4,[r0],#2
 strh r4,[r1],#2
 subs r3,r3,#1
 bne 1b
 ldr pc,=0x08826DB0
 .equ FACE_X,16
 .equ FACE_Y,78
 .equ COLOURS,0xE000                    @ and tiles from 768 on: faces.c counts from there
2: .hword FACE_Y,             FACE_X+0x8000,    768+160+COLOURS,0       @ 32 x 32
 .hword FACE_Y+0x8000,      FACE_X+32+0x8000, 768+176+COLOURS,0       @ 16 x 32
 .hword FACE_Y+32+0x4000,   FACE_X+0x8000,    768+184+COLOURS,0       @ 32 x 16
 .hword FACE_Y+32,          FACE_X+32+0x4000, 768+224+COLOURS,0       @ 16 x 16
 .ltorg

@ 088280AC and 0904FE40
 .global show_page_entry
show_page_entry:
 ldr r12,=show_page
 bx r12
 .global show_story_page_entry
show_story_page_entry:
 ldr r12,=show_story_page
 bx r12
 .ltorg

@ Instead of 08C9CDA0
 .global draw_people_entry
draw_people_entry:
 ldr r12,=draw_people
 bx r12
 .ltorg
