@ PSIII NAMES: the three long names in the game's four-tile fields.
@ Called after psiii_names_text.s has tried the eleven ordinary names.
@ NAMES is already validated. r0 = reversed four-letter word, r4 = byte
@ requested, r7 = last byte of this party name. The save/character record
@ remains unchanged. Reuse the collection's existing 32-pixel name pictures.
 .syntax unified
 .arm
 .section .text.ps3_compact_name,"ax"
 .align 2
 .global ps3_compact_name
ps3_compact_name:
 ldr r6,=names
 mov r2,#0x80
1:
 ldr r1,[r6],#4
 cmp r0,r1
 beq 2f
 add r2,r2,#4
 cmp r2,#0x8c
 bne 1b
 ldr pc,=0x0944A54C             @ no match: next party record, as before
2:
 sub r3,r4,r7
 rsb r3,r3,#3                  @ text is stored in reverse address order
 add r0,r2,r3                  @ 80h..8Bh, unused Japanese font tiles
 sub r1,r0,#0x80
 ldr r2,=0x0905D95C            @ Marlena, Searren, Shiin (four tiles each)
 add r2,r2,r1,lsl #5
 ldr r3,=0x06000000            @ PSIII's GBA window character block (BG char base 0)
 add r3,r3,r0,lsl #5
 mov r6,#16                    @ VRAM permits halfword stores, not bytes
3:
 ldrh r1,[r2],#2
 strh r1,[r3],#2
 subs r6,r6,#1
 bne 3b
 ldr pc,=0x0944A490             @ return this tile code via original epilogue
 .ltorg
names:
 .word 0x4D616961               @ Maia -> Marlena
 .word 0x5772656E               @ Wren -> Searren
 .word 0x5365616E               @ Sean -> Shiin
