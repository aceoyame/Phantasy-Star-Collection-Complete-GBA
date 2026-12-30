@ Incoming attacks only. Frame +40 is the chosen target. Frame +32 is
@ unused before AB92 and only tested as a Boolean afterwards. Store that
@ Boolean in bit 31 and use the low 24 bits for visibility and previous X.
.syntax unified
.thumb
.align 2
.global begin_hit, remember_result, end_hit
.thumb_func
begin_hit:
 mov r3, sp
 b target_begin
.thumb_func
remember_result:
 cmp r0, #0
 beq 1f
 movs r0, #1
 lsls r0, r0, #31
 ldr r1, [sp, #32]
 orrs r0, r1
 str r0, [sp, #32]
1:
 ldr r0, [sp, #44]
 bx lr
.thumb_func
end_hit:
 ldr r0, [sp, #32]
 push {r4,lr}
 bl target_end
 movs r0,r6
 movs r1,r5
 pop {r4,pc}

@ The damage tag uses the same X as the fighter while isolated.
.arm
.align 2
.global hit_number
hit_number:
 ldr ip,=0x02024007
 ldrb ip,[ip]
 cmp ip,r5
 bne 2f
 ldr ip,=0x02024004
 ldrb ip,[ip]
 cmp ip,r4,lsl r5
 ldreq ip,=0x02025496
 ldrheq r0,[ip]
2:
 ldr pc,=0x08807850
 .ltorg
