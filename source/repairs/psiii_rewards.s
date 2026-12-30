@ PSIII battle rewards x1..x4 (replaces the routine at 0x0846548C, called once per victory from 0x080B92A6).
@ In: r3 = 0x03004000.  Out: r4 = r0 = [r3,#0x38].  XP total at r4-0x83, Meseta total at r4-0x87 (32 bit each).
@ The game hands out XP as a 16-bit share per living member, so the multiplied total is capped at 65535 x living members.
 .syntax unified
 .thumb
 .section .jump2,"ax"
 .align 2
 push {r1,r2,r3,r5,r6,r7,lr}
 ldr r1,1f
 bx r1
 nop
1: .word p3rew+1
 .section .new2,"ax"
 .align 2
 .thumb_func
p3rew:
 ldr r4,[r3,#0x38]
 ldr r3,=0x084654E5          @ validated options record, or 0
 bl 9f
 cmp r0,#0
 beq 6f
 movs r7,r0
 ldrb r2,[r7,#4]             @ XP multiplier - 1
 cmp r2,#0
 beq 4f
 ldr r0,=0x02002FD8          @ party size - 1
 ldrh r6,[r0]
 cmp r6,#4
 bls 1f
 movs r6,#4
1: movs r5,#0
 ldr r1,=0x02003F4C          @ HP of the first member; the others follow downwards
2: ldrh r0,[r1]
 cmp r0,#0
 beq 3f
 adds r5,#1
3: subs r1,#0x80
 subs r6,#1
 bpl 2b
 cmp r5,#0
 bne 3f
 movs r5,#1
3: ldr r6,=0xFFFF
 muls r6,r5
 movs r3,r4
 subs r3,#0x83
 bl 7f
4: ldrb r2,[r7,#5]             @ Meseta multiplier - 1
 cmp r2,#0
 beq 6f
 movs r3,r4
 subs r3,#0x87
 movs r6,#0
 mvns r6,r6
 bl 7f
6: movs r0,r4
 pop {r1,r2,r3,r5,r6,r7,pc}
7: ldrh r0,[r3,#2]             @ [r3] = min([r3] * (r2+1), r6)
 lsls r0,#16
 ldrh r1,[r3]
 orrs r0,r1
 movs r1,r0
8: adds r0,r1
 bcs 5f
 cmp r0,r6
 bhi 5f
 subs r2,#1
 bne 8b
 b 4f
5: movs r0,r6
4: strh r0,[r3]
 lsrs r0,#16
 strh r0,[r3,#2]
 bx lr
9: bx r3
 .pool
