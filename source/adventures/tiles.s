@ PSC 0608 FM R3 host kernels. ARM7TDMI. Each blob is position independent, is copied
@ to the stack (IWRAM) and runs there. Output is bit-identical to the code it replaces.
.syntax unified
.cpu arm7tdmi
.arm
.text
.equ TILES, 0x02012288
.equ KEYQ,  0x0600a800      @ KEYP = KEYQ+0x200
.equ SCR,   0x0600c800      @ tilemap rows 32..63: hash heads/links during build, zeroed after
.equ SAVE,  0x0600dfc0      @ same area of the second tilemap: register save

.global build_entry, verify_entry, fill_entry

@ in r0=attribute key, r12=VRAM destination. clobbers r2-r12; keeps r0,r1,lr
.macro CONVERT
 mov r3,r0,lsl #21
 ldr r7,tiles
 add r3,r7,r3,lsr #16          @ raw 4bpp tile
 mov r5,#4
 tst r0,#0x1000                @ vertical flip
 addne r3,r3,#28
 rsbne r5,r5,#0
 mov r6,r0,lsr #9
 and r6,r6,#0x30               @ palette bank
 adr r7,masks
 ldmia r7,{r7,r8,r9}
 mov r2,#8
1:
 ldr r4,[r3],r5
 tst r0,#0x800                 @ horizontal flip
 bne 2f
 eor r10,r4,r4,ror #16         @ reverse the eight nibbles
 bic r10,r10,#0xff0000
 mov r4,r4,ror #8
 eor r4,r4,r10,lsr #8
 and r10,r7,r4,lsr #4
 and r4,r4,r7
 orr r4,r10,r4,lsl #4
2:
 mov r10,r4,lsr #16
 mov r11,r4,lsl #16
 orr r10,r10,r10,lsl #8
 orr r11,r11,r11,lsr #8
 and r10,r10,r8
 and r11,r8,r11,lsr #8
 orr r10,r10,r10,lsl #4
 orr r11,r11,r11,lsl #4
 and r10,r10,r7
 and r11,r11,r7
 orr r4,r10,r10,lsr #1
 orr r4,r4,r4,lsr #2
 and r4,r4,r9
 mla r10,r4,r6,r10
 orr r4,r11,r11,lsr #1
 orr r4,r4,r4,lsr #2
 and r4,r4,r9
 mla r11,r4,r6,r11
 stmia r12!,{r10,r11}
 subs r2,r2,#1
 bne 1b
.endm

@ in r0=attribute key. out r4=FNV over the raw tile. clobbers r2,r3,r5-r8,r10
.macro FNV
 mov r3,r0,lsl #21
 ldr r7,tiles
 add r3,r7,r3,lsr #16
 ldr r4,fnv0
 ldr r5,prime
 mov r2,#2
1:
 ldmia r3!,{r6,r7,r8,r10}
 eor r4,r4,r6
 mul r4,r5,r4
 eor r4,r4,r7
 mul r4,r5,r4
 eor r4,r4,r8
 mul r4,r5,r4
 eor r4,r4,r10
 mul r4,r5,r4
 subs r2,r2,#1
 bne 1b
.endm


@ copy a blob to sp (whole 16-byte groups). clobbers r0-r6
.macro COPYBLOB from,to
 ldr r0,=\from
 mov r1,sp
 ldr r2,=\to
9: ldmia r0!,{r3-r6}
 stmia r1!,{r3-r6}
 cmp r0,r2
 blo 9b
.endm

@ ==================================================================== build
@ From Thumb 0x08C28A60. sp = caller frame. r4 (map signature) and r7-r11 survive.
@ 1. dedupe the 28x40 cells of both layers into key tables and byte tilemaps
@ 2. convert and hash every collected tile
.equ MSIZE,(map_end-map_blob+15)&~15
.equ TSIZE,(tile_end-tile_blob+15)&~15
build_entry:
 ldr r12,=SAVE
 stmia r12,{r4,r7-r11}
 str sp,[r12,#24]
 ldr r11,[sp,#0xbc]
 mov r11,r11,lsl #13           @ P layer source offset
 mvn r1,#0
 ldr r2,=KEYQ
 strh r1,[r2]
 add r2,r2,#0x200
 strh r1,[r2]
 mov r0,#0                     @ clear both 0x1000-byte tilemaps
 mov r1,#0
 mov r3,#0
 mov r4,#0
 ldr r2,=0x0600c000
 ldr r5,=SAVE
1: stmia r2!,{r0,r1,r3,r4}     @ everything below SAVE
 cmp r2,r5
 blo 1b
 str r0,[r5,#28]
 add r5,r5,#32
 stmia r5!,{r0,r1,r3,r4}
 stmia r5!,{r0,r1,r3,r4}
 sub sp,sp,#MSIZE
 COPYBLOB map_blob,map_end
 sub r5,r11,#0xc000
 ldr r4,=(TILES+0xc000)
 mov r7,#1
 mov r8,#1
 ldr r11,=0x0600c000
 mov pc,sp

map_exit:                      @ r6=0 finished, else overflow. r7,r8 = counts
 ldr r12,=SCR                  @ zero the hash scratch
 mov r0,#0
 mov r1,#0
 mov r2,#0
 mov r3,#0
1: stmia r12!,{r0-r3}
 tst r12,#0x7f0                @ 0x0600c800..0x0600cfff
 bne 1b
 ldr r12,=SAVE
 ldr sp,[r12,#24]
 str r7,[sp,#0xb0]
 str r8,[sp,#0xb8]
 cmp r6,#0
 moveq r1,#1
 movne r1,#0
 str r1,[sp,#0x80]             @ finished flag
 mov r1,#0x06000000
 str r1,[sp,#0x88]
 sub sp,sp,#TSIZE
 mov r10,#1                    @ convert everything
 bl tiles_both
 add sp,sp,#TSIZE
 ldr r12,=SAVE
 ldmia r12,{r4,r7-r11}
 mov r1,#0
 mov r2,#0
 mov r3,#0
 stmia r12!,{r1,r2,r3}
 stmia r12!,{r1,r2,r3}
 str r1,[r12]
 ldr r0,[sp,#0xb8]
 ldr r1,[sp,#0x80]
 cmp r1,#0
 ldrne r2,=0x08c28c6f          @ finished
 ldreq r2,=0x08c28c93          @ overflow: original fallback
 bx r2

@ sp=blob space, r7/r8=Q/P counts, r10=force. returns to lr
tiles_both:
 mov r9,lr
 COPYBLOB tile_blob,tile_end
 str r9,[sp,#rback-tile_blob]
 str r10,[sp,#force-tile_blob]
 str r8,[sp,#countp-tile_blob]
 ldr r1,=KEYQ
 add lr,r1,r7,lsl #1
 ldr r2,=(0x06017800-2*KEYQ)
 str r2,[sp,#kstore-tile_blob]
 ldr r2,=(0x06000000-32*KEYQ)
 str r2,[sp,#kdst-tile_blob]
 ldr r2,=tiles_p
 str r2,[sp,#layerdone-tile_blob]
 mov pc,sp
tiles_p:
 ldr r8,[sp,#countp-tile_blob]
 ldr r0,=0x02000070
 ldr r0,[r0]
 sub r0,r0,#2
 cmp r0,#6
 ldrls r2,=(0x06017400-2*(KEYQ+0x200))
 ldrhi r2,=(0x0600b000-2*(KEYQ+0x200))
 str r2,[sp,#kstore-tile_blob]
 ldr r2,=(0x06004000-32*(KEYQ+0x200))
 str r2,[sp,#kdst-tile_blob]
 ldr r1,=(KEYQ+0x200)
 add lr,r1,r8,lsl #1
 ldr r2,[sp,#rback-tile_blob]
 str r2,[sp,#layerdone-tile_blob]
 mov pc,sp

@ =================================================================== verify
@ From Thumb 0x08C2897E (map signature unchanged): re-hash cached tiles and
@ reconvert the ones whose pixels changed. Continues at 0x08C28D28.
verify_entry:
 push {r7-r11}
 ldr r0,=0x0600b820
 ldr r7,[r0,#0x24]
 ldr r8,[r0,#0x28]
 sub sp,sp,#TSIZE
 mov r10,#0
 bl tiles_both
 add sp,sp,#TSIZE
 pop {r7-r11}
 ldr r2,=0x08c28d29
 bx r2
 .ltorg

 .balign 4
map_blob:
 mov r6,#28<<16
 orr r6,r6,#20
cell:
 ldr r1,keyq
 mov r10,#1                    @ marker leaves after four bytes
3:
 ldrh r0,[r4]
 mov r2,r7
 bl look
 mov r7,r2
 orr r10,r0,r10,lsl #8         @ collects Q0 P0 Q1 P1
 add r1,r1,#0x200
 ldrh r0,[r4,r5]
 mov r2,r8
 bl look
 mov r8,r2
 movs r10,r10,lsl #8           @ carry = marker leaving on the last byte
 orr r10,r10,r0
 sub r1,r1,#0x200
 add r4,r4,#2
 bcc 3b
 mov r0,r10,lsr #24            @ Q0
 and r2,r10,#0xff00            @ Q1
 orr r0,r0,r2
 add r3,r11,#0x1000
 strh r0,[r11],#2
 mov r0,r10,lsl #8
 mov r0,r0,lsr #24             @ P0
 orr r0,r0,r10,lsl #8          @ P1 (strh keeps 16 bits)
 strh r0,[r3]
 sub r6,r6,#1
 tst r6,#0xff
 bne cell
 add r4,r4,#48
 add r11,r11,#24
 add r6,r6,#20
 subs r6,r6,#1<<16
 cmp r6,#1<<16
 bhs cell
 mov r6,#0
leave:
 ldr pc,exitp

look:                          @ r0=key r1=key table r2=count -> r0=index r2=count
 mov r3,r0,lsl #21
 mov r3,r3,lsr #21
 sub r3,r3,#0x22c
 sub r3,r3,#1
 cmp r3,#0xee
 movlo r0,#0                   @ text-window tile
 cmp r0,#0
 moveq pc,lr
 eor r3,r0,r0,lsr #8
 and r3,r3,#0xff
 add r12,r1,#0x2000
4:
 add r12,r12,r3,lsl #1
 ldrh r3,[r12]
 cmp r3,#0
 beq miss
 add r9,r1,r3,lsl #1
 ldrh r9,[r9]
 cmp r9,r0
 moveq r0,r3
 moveq pc,lr
 add r12,r1,#0x2400
 b 4b
miss:
 cmp r2,#0x100
 bhs leave                     @ r6 is non-zero here
 strh r2,[r12]                 @ append to chain (or set head)
 add r3,r1,r2,lsl #1
 strh r0,[r3]
 mov r0,r2
 add r2,r2,#1
 mov pc,lr
keyq: .word KEYQ
exitp: .word map_exit
map_end:
 .balign 16

tile_blob:                     @ r1=key table lr=end
5:
 add r1,r1,#2
 cmp r1,lr
 ldrhs pc,layerdone
 ldrh r0,[r1]
 FNV
 ldr r3,kstore
 add r3,r3,r1,lsl #1
 ldr r2,[r3]
 ldr r5,force
 cmp r2,r4
 cmpeq r5,#0
 beq 5b
 str r4,[r3]
 ldr r12,kdst
 add r12,r12,r1,lsl #5
 CONVERT
 b 5b
tiles: .word TILES
masks: .word 0x0f0f0f0f,0x00ff00ff,0x01010101
fnv0: .word 0x811c9dc5
prime: .word 0x01000193
kstore: .word 0
kdst: .word 0
force: .word 0
layerdone: .word 0
rback: .word 0
countp: .word 0
tile_end:
 .balign 16

@ ===================================================================== fill
@ Replaces ARM 0x0925024C..0x09250293. r0=RLE r1=dest r3=run word r4=literal words
@ r5,ip=blanked range r6=end. r0-r6,ip are dead at the exit 0x09250294.
.equ FSIZE,(fill_end-fill_blob+15)&~15
fill_entry:
 mov r2,sp
 sub sp,sp,#FSIZE+32
 stmia sp,{r7-r11,lr}
 add lr,sp,#32
 ldr r7,=fill_blob
 mov r8,#FSIZE/16
1: ldmia r7!,{r2,r9,r10,r11}
 stmia lr!,{r2,r9,r10,r11}
 subs r8,r8,#1
 bne 1b
 add r2,sp,#32+FSIZE-64        @ sixteen literal words follow the code
 ldmia r4!,{r7-r11,lr}
 stmia r2!,{r7-r11,lr}
 ldmia r4!,{r7-r11,lr}
 stmia r2!,{r7-r11,lr}
 ldmia r4!,{r7-r10}
 stmia r2!,{r7-r10}
 sub r4,r2,#64
 mov r7,r3
 mov r8,r3
 mov r9,r3
 add pc,sp,#32
fill_exit:
 ldmia sp,{r7-r11,lr}
 add sp,sp,#FSIZE+32
 ldr r0,=0x02000020            @ interrupt handler asks for another audio slot
 ldrb r0,[r0]
 cmp r0,#0
 ldrne r12,=0x086e21b8         @ same service call the stock drawing code makes
 movne lr,pc
 bxne r12
 ldr pc,=0x09250294
 .ltorg
 .balign 4
fill_blob:
1: ldrb r2,[r0],#1
 tst r2,#0x80
 bne 2f
 ldr r2,[r4,r2,lsl #2]
 cmp r1,r5
 blo 3f
 cmp r1,ip
 movlo r2,r3
3: str r2,[r1],#4
 cmp r1,r6
 blo 1b
 ldr pc,6f
2: sub r2,r2,#0x7f             @ run length 1..128
4: subs r2,r2,#4
 stmiahs r1!,{r3,r7,r8,r9}
 bhi 4b
 beq 5f
 tst r2,#2
 stmiane r1!,{r3,r7}
 tst r2,#1
 strne r3,[r1],#4
5: cmp r1,r6
 blo 1b
 ldr pc,6f
6: .word fill_exit
 .balign 16
 .space 64
fill_end:
.if MSIZE>400
.print "map blob too large"
.endif
.if TSIZE+20>400
.print "tile blob too large"
.endif
