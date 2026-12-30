.syntax unified
.arm
@ Wrapper 08CB0D40 already saved r0-r3, ip and lr, and copied both stack arguments.
@ Use exact source pointer, crop and length. Fall through to original cache on miss.
 ldr ip,[sp,#4]
 sub ip,ip,#40
 cmp ip,#46
 bhs miss
 push {r4,r5}
 adr r4,table
 add r4,r4,ip,lsl #3
 cmp r2,#0
 cmpeq r3,#240
 beq lookup
 cmp r2,#100
 cmpeq r3,#40
 bne restore
 add r4,r4,#368
 ldr r5,[r4]
 cmp r1,r5
 addne r4,r4,#368
lookup:
 ldr r5,[r4]
 cmp r1,r5
 bne restore
 ldr r1,[r4,#4]
 mov r2,r3
 pop {r4,r5}
 ldr pc,copy
restore:
 pop {r4,r5}
miss:
 ldr pc,original
copy: .word 0x08cb0c88
original: .word 0x08c1fe48
table:
