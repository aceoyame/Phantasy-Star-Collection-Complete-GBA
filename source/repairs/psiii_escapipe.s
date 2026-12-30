@ PSIII: may the Escapipe be used here?  r6 = place flags (bit 4 = dungeon).  Replaces the routine at 0x08476A60 (called from 0x080AB124).
@ WARP on : allowed everywhere, but only once a return point exists (map/y/x at 0x02002ECE..ED4 are written when a dungeon is entered).
@ FIXES on: not in the opening prison (event word 0x02002FE0 and byte 0x020040F8 still 0).   Otherwise: the original rule.
 .syntax unified
 .thumb
 .section .jump,"ax"
 .align 2
 push {r1-r5,lr}
 ldr r1,1f
 bx r1
 nop
1: .word p3esc+1
 .section .new,"ax"
 .align 2
 .thumb_func
p3esc:
 ldr r3,=0x084654E5          @ validated PSIII options record, or 0
 bl 9f
 cmp r0,#0
 beq 5f
 ldrb r1,[r0,#9]             @ WARP
 cmp r1,#0
 beq 3f
 ldr r1,=0x02002ED0
 ldrh r0,[r1]
 ldrh r2,[r1,#2]
 orrs r0,r2
 beq 6f                      @ no dungeon entered yet: refuse
 movs r0,#0x10
 b 6f
3: ldrb r1,[r0,#8]             @ FIXES
 cmp r1,#0
 beq 5f
 movs r0,#0x10
 tst r6,r0
 beq 5f
 ldr r1,=0x02002FE0
 ldrh r1,[r1]
 cmp r1,#0
 bne 5f
 ldr r1,=0x020040F8
 ldrb r1,[r1]
 cmp r1,#0
 bne 5f
 movs r0,#0
 b 6f
5: movs r0,#0x10
 ands r0,r6
6: pop {r1-r5,pc}
9: bx r3
 .pool
