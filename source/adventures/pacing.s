@ R5: text-adventure frame pacing.  Entered by the branch at 0x086E2298 (md_wait_pace, audio running); lr = its caller.
@ One guest loop per real frame, measured with the free-running timer pair 2/3, two frames of catch-up, audio serviced
@ while waiting.  Holding L skips the wait.  Always ends in the original ring wait 0x08669E00.
 .arm
 .syntax unified
 .section .text
 .global ta_pace
 .global ta_rate
 .global ta_service
 .global ta_eeload
 .global ta_vbwait
ta_pace:
 ldr r1,=0x02000070          @ running game (2..9 = the eight PSII text adventures)
 ldrb r1,[r1]
 sub r1,r1,#2
 cmp r1,#7
 bhi 9f
 push {r4-r8,lr}
 mov r4,#0x04000000
 add r4,r4,#0x108            @ timer 2 count; +4 timer 3, -4 timer 1 (audio samples left in the slot), +0x28 keys
 ldr r5,=0x0200003C          @ next loop deadline
 ldr r6,=280896              @ cycles in one frame
1:ldrh r0,[r4,#4]
 ldrh r1,[r4]
 ldrh r2,[r4,#4]
 cmp r0,r2
 bne 1b
 orr r7,r1,r0,lsl #16        @ now
 ldrh r0,[r4,#0x28]
 tst r0,#0x200
 beq 7f                      @ L held: run on
 ldr r8,[r5]
 sub r0,r8,r7                @ time left
 add r1,r0,r6,lsl #1
 cmp r1,r6,lsl #2
 bhi 7f                      @ more than two frames away on either side: start again from now
 cmp r0,#0
 ble 8f
 cmp r0,#0x20000             @ room for one more sound slot before the deadline?
 blt 2f
 ldr r1,=0x02000028
 ldrb r2,[r1]
 ldrb r3,[r1,#1]
 sub r2,r2,r3
 and r2,r2,#15
 cmp r2,#LEAD
 bhs 2f
 mov r2,#1
 strb r2,[r1,#-6]            @ "game frame running": the producer only works while it is set
 ldr r12,=0x086E21B8
 mov lr,pc
 bx r12
 ldr r1,=0x02000022
 mov r2,#0
 strb r2,[r1]
 b 1b
2:ldrh r1,[r4,#-4]
 rsb r1,r1,#0x10000
 add r1,r1,#2
 ldr r2,=1232
 mul r3,r1,r2                @ time to the next audio interrupt
 cmp r0,r3
 svcgt 0x20000               @ it comes before the deadline: sleep until then
 b 1b
7:mov r8,r7
8:add r8,r8,r6
 str r8,[r5]
 pop {r4-r8,lr}
9:ldr r1,=0x08669E00
 bx r1
@ Render limiter: loops are now whole frames apart, so accept a present that is up to 0.58 frame short of its interval.
ta_rate:
 add r0,r0,#0x28000
 ldr pc,=0x09256000
@ Audio service 0x086E21B8.  The slot interrupt raises a single request flag, so a request missed during a long redraw was
@ lost for good and the queue ran thinner until it emptied.  Run the original service, then: ask again until LEAD slots
@ are queued, and when the queue is thin make up to three slots in one go (text adventures only).
ta_service:
 push {r4-r6,lr}
 ldr r4,=0x02000028          @ next slot to fill; +1 slot being played
 mov r6,#3
1:ldrb r5,[r4]
 bl 3f
 ldr r0,=0x02000070
 ldrb r0,[r0]
 sub r0,r0,#2
 cmp r0,#7
 bhi 2f
 ldrb r0,[r4]
 cmp r0,r5
 beq 2f                      @ nothing was produced
 ldrb r1,[r4,#1]
 sub r0,r0,r1
 and r0,r0,#15
 cmp r0,#LEAD
 bhs 2f
 mov r1,#1
 strb r1,[r4,#-8]            @ request flag 0x02000020
 cmp r0,#LEAD-1
 bhs 2f
 subs r6,r6,#1
 bne 1b
2:pop {r4-r6,lr}
 bx lr
3:ldr r0,=0x02000020         @ the instruction replaced at the service entry
 ldr pc,=0x086E21BC
 .equ LEAD,5
@ Save-chip image loader: the eight games carry a SEGA NET 128-byte EEPROM library.  With a blank or foreign image it formats
@ the chip by writing and verifying 64 words, one word per game loop, through the title and controls screens.  Repair the
@ image here exactly as the library would (invalid block -> zeros plus checksum 0x5A); valid blocks are left alone.
ta_eeload:
 push {r4-r7,lr}
 bl 3f
 ldr r4,=0x02022488
 adr r5,ta_eetab
 mov r6,#18
1:ldrb r0,[r5],#1            @ block start and end in words
 ldrb r1,[r5]
 sub r1,r1,r0
 add r0,r4,r0,lsl #1
 lsl r1,r1,#1
 sub r1,r1,#1               @ data bytes; the checksum follows
 mov r2,#0x5A
 mov r3,r1
2:ldrb r7,[r0],#1
 add r2,r2,r7
 subs r3,r3,#1
 bne 2b
 and r2,r2,#255
 ldrb r7,[r0]
 cmp r7,r2
 beq 5f
 mov r2,#0x5A
 strb r2,[r0]
 mov r2,#0
4:strb r2,[r0,#-1]!
 subs r1,r1,#1
 bne 4b
5:subs r6,r6,#1
 bne 1b
 pop {r4-r7,lr}
 bx lr
3:push {r11,lr}               @ the instruction replaced at the loader's entry
 ldr pc,=0x086E20CC
@ Palette updates wait for vertical blank inside the screen update.  Use that wait for pending audio when at least 100
@ scanlines remain; r0 (new DISPCNT) and r1 (register base) stay intact.
ta_vbwait:
 ldrh r2,[r1,#6]
 cmp r2,#0xA0
 blo 1f
 cmp r2,#0xE2
 ldrlo pc,=0x09047958
 b 2f
1:cmp r2,#60
 bhs ta_vbwait
2:ldr r2,=0x02000020
 ldrb r2,[r2]
 cmp r2,#0
 beq ta_vbwait
 push {r0,r1,r3,r4,r12,lr}
 ldr r12,=0x086E21B8
 mov lr,pc
 bx r12
 pop {r0,r1,r3,r4,r12,lr}
 b ta_vbwait
 .ltorg
ta_eetab:.byte 0,1,7,10,13,14,18,22,26,30,33,36,40,44,48,52,56,60,64
 .balign 4
 .ltorg
