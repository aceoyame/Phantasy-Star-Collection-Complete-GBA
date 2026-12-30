@ PSIII change of generation: called through the literal at 0x084655B4 instead of 0x09272100 (FIXES: drops the old
@ generation's story items and its Escapipe permission).  Added: with WARP on the Escapipe asks only for a stored return
@ point, so the previous hero's point is forgotten here; otherwise the new hero could jump into the old story's dungeon.
 .syntax unified
 .thumb
 .section .new4,"ax"
 .align 2
 .thumb_func
p3gen:
 push {r4,lr}
 ldr r3,=0x084654E5             @ validated PSIII options record, or 0
 bl 9f
 cmp r0,#0
 beq 1f
 ldrb r0,[r0,#9]                @ WARP
 cmp r0,#0
 beq 1f
 movs r1,#0
 ldr r0,=0x02002ED0
 strh r1,[r0]
 strh r1,[r0,#2]
1: ldr r3,=0x09272100
 bl 9f
 pop {r4,pc}
9: bx r3
 .ltorg
