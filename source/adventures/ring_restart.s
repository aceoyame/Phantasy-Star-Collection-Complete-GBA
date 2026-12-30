@ PSC 0608 FM R3: resume the live FM ring after an underrun without clearing it.
.syntax unified
.cpu arm7tdmi
.arm
.text
.global stop_entry, produced_entry, init_entry
.equ RING,0x02025714
.equ PLAYED,0x24             @ unused ring word: absolute sample at which playback stopped

@ From reserve.s when the queue is empty and fewer than 304 samples remain.
@ r7=RING, r0=samples since epoch. Falls into the stock stop handler.
stop_entry:
 ldr r1,[r7,#16]
 cmp r1,#0
 ldreq r1,[r7,#8]
 addeq r0,r0,r1
 streq r0,[r7,#PLAYED]
 ldr pc,=0x08c4d840

@ Replaces the last two instructions of the slot producer (0x08C77F2C).
produced_entry:
 and r1,r1,#15
 strb r1,[r9]
 ldr r2,=RING
 ldr r1,[r2,#16]
 cmp r1,#2
 bne 1f
 ldr r0,=0x02000070
 ldr r0,[r0]
 sub r0,r0,#2
 cmp r0,#8
 bhs 1f
 ldr r0,=0x020260f0          @ ring owned by this game session
 ldr r0,[r0]
 ldr r1,=0x50433182
 cmp r0,r1
 bne 1f
 ldr r1,[r2,#PLAYED]
 cmp r1,#0
 blne resume
1: ldr pc,=0x08c77f34

@ Wraps the per-game-frame start/recovery check (0x0920D840).
init_entry:
 push {r0-r3,lr}
 ldr r2,=RING
 ldr r1,=0x020260f0
 ldr r1,[r1]
 ldr r3,=0x50433182
 cmp r1,r3
 ldreq r1,[r2,#16]
 cmpeq r1,#2
 ldreq r1,[r2,#PLAYED]
 bne 2f
 cmp r1,#0
 beq 2f
 push {r12}
 bl resume
 pop {r12}
 pop {r0-r3,lr}
 bx lr
2: pop {r0-r3,lr}
 push {r0-r3,lr}             @ displaced instruction
 ldr pc,=0x0920d844

@ Restart playback three slots plus the queued slots behind the write position.
@ Clobbers r0-r3,r12.
resume:
 push {r4-r8,lr}
 mrs r8,cpsr
 orr r0,r8,#0x80
 msr cpsr_c,r0
 ldr r7,=RING
 ldr r0,=0x0200002a          @ queued slot flags
 mov r1,#3
 mov r2,#16
1: ldrb r3,[r0],#1
 add r1,r1,r3
 subs r2,r2,#1
 bne 1b
 mov r0,#228
 mul r2,r0,r1                @ wanted lead
 ldr r3,[r7,#4]              @ written
 ldr r0,[r7,#PLAYED]
 sub r0,r3,r0                @ rendered but never heard
 cmp r0,r2
 blt 9f
 sub r3,r3,r2
 bic r3,r3,#15               @ FIFO burst boundary
 ldr r4,[r7,#8]
 ldr r5,[r7,#12]
2: sub r2,r3,r4
 cmp r2,#4608
 addhs r4,r4,#4608
 addhs r5,r5,#1
 bhs 2b
 str r4,[r7,#8]
 str r5,[r7,#12]
 mov r0,#0
 str r0,[r7,#PLAYED]
 mov r6,#0x04000000
 add r5,r6,#0x100
 strh r0,[r6,#0xc6]
 strh r0,[r6,#0xd2]
 strh r0,[r5,#2]
 ldr r0,=0x06014000
 add r0,r0,r2
 str r0,[r6,#0xbc]
 ldr r0,=0x02024100
 add r0,r0,r2
 str r0,[r6,#0xc8]
 add r0,r6,#0xa0
 str r0,[r6,#0xc0]
 add r0,r0,#4
 str r0,[r6,#0xcc]
 ldr r0,=0xb6400004
 str r0,[r6,#0xc4]
 str r0,[r6,#0xd0]
 ldrh r0,[r6,#0x82]
 orr r0,r0,#0xbb00
 strh r0,[r6,#0x82]          @ reset and route both FIFOs
 ldr r0,=0xfb30
 strh r0,[r5]                @ 1232 cycles per sample
 mov r0,#1232
 mul r4,r0,r2
 add r5,r5,#8
3: ldrh r0,[r5,#4]
 ldrh r1,[r5]
 ldrh r2,[r5,#4]
 cmp r0,r2
 bne 3b
 orr r0,r1,r0,lsl #16
 sub r0,r0,r4
 str r0,[r7,#56]
 mov r0,#0x80
 strh r0,[r5,#-6]            @ timer 0 on
 mov r0,#0
 str r0,[r7,#16]
9: msr cpsr_c,r8
 pop {r4-r8,lr}
 bx lr
 .ltorg
