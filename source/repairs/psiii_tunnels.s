@ PSIII map loader, first eight bytes (0x08089E54): current map 0x02002FDC = requested map 0x02002FDA.
@ Added here, because nothing in the game did either of them:
@  1. leaving one of the six restored tunnel interiors (140 142 144 510 512 592, used by nothing else) leads to the
@     tunnel's own end.  The stairs still carry the exits of the passages these interiors were copied from.
@  2. bit n of 0x02004301 records the worlds reached so far; the TUNNELS doors and the Snow stock ask for these bits.
@ Requested place: map 0x02002FDA, x 0x02002FB4, y 0x02002FB2, view x 0x02002FB1, view y 0x02002FB0.
 .syntax unified
 .thumb
 .section .jump3,"ax"
 .align 2
 ldr r0,1f
 bx r0
1: .word p3map+1
 .section .new3,"ax"
 .align 2
 .thumb_func
p3map:                          @ r1 r2 r4-r6 are free here: the loader sets them again before using them
 ldr r0,=0x02002FDA
 ldrh r7,[r0]                   @ requested map
 ldrh r6,[r0,#2]                @ map being left
 ldr r3,=0x02002FB0
 ldr r4,=0x0938661C             @ tunnels, 30 bytes: world A, world B, interior, x y vx vy at A, x y vx vy at B, .., +28 kind
 movs r5,#6
1: ldrh r1,[r4,#4]
 cmp r1,r6
 beq 2f
 adds r4,#30
 subs r5,#1
 bne 1b
 b 5f
2: ldrb r1,[r4,#28]
 movs r2,#28
 muls r1,r2
 ldr r2,=0x093865AC             @ interiors by kind, 2*14 bytes: arrival x y vx vy, old exit map x y
 adds r1,r2
 movs r5,#0                     @ side A
3: ldrh r2,[r1,#8]
 cmp r2,r7
 bne 4f
 ldrh r2,[r1,#10]
 ldrh r6,[r3,#4]
 cmp r2,r6
 bne 4f
 ldrh r2,[r1,#12]
 ldrh r6,[r3,#2]
 cmp r2,r6
 bne 4f
 ldrh r7,[r4,r5]                @ world of this side
 strh r7,[r0]
 lsls r5,#2
 adds r4,r5                     @ side B: 8 bytes on
 ldrh r2,[r4,#6]
 strh r2,[r3,#4]                @ x
 ldrh r2,[r4,#8]
 strh r2,[r3,#2]                @ y
 ldrb r2,[r4,#10]
 strb r2,[r3,#1]                @ view x
 ldrb r2,[r4,#12]
 strb r2,[r3]                   @ view y
 b 5f
4: adds r1,#14
 adds r5,#2                     @ side B
 cmp r5,#2
 beq 3b
5: adr r4,9f                    @ worlds reached
6: ldrh r1,[r4]
 cmp r1,#0
 beq 8f
 cmp r1,r7
 beq 7f
 adds r4,#4
 b 6b
7: ldrh r2,[r4,#2]
 ldr r1,=0x02004301
 ldrb r5,[r1]
 orrs r5,r2
 strb r5,[r1]
8: ldr r3,=0x02002FDC
 strh r7,[r3]
 ldr r1,=0x08089E5D
 bx r1
 .align 2
9: .hword 2,1, 486,1, 490,1, 4,2, 14,2, 484,2, 888,2, 6,4, 8,8, 10,16, 12,32, 0,0
 .ltorg
