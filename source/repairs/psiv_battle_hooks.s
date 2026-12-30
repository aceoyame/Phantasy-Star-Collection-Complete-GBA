@ PSIV: two option hooks were calls (BL) placed inside routines that keep a constant in LR, so every pass through them
@ lost it.  Curing somebody in battle then copied agility and dexterity from an unrelated address and wrote there too.
@ Same decisions as before, but entered by branches; LR and all other registers survive.
@ OPTGET = option reader of this lane (r0 = 0: FIXES).
 .syntax unified
 .arm
 .section .j1,"ax"
 b cure1                         @ 0x088434E4, was BL 0x0922C604: remember the condition before the cure
 .section .j2,"ax"
 b cure2                         @ 0x0884372C, was BL 0x0922C610: with FIXES a cure that cures nothing changes nothing
 .section .new9,"ax"
cure1:
 ldrb r0,[r8,#-6]
 str r0,[sp,#12]
 b back1
cure2:
 push {r0-r3,ip,lr}
 mov r0,#0
 bl OPTGET
 cmp r0,#0
 pop {r0-r3,ip,lr}
 beq 1f
 sub r1,r7,#0x13
 cmp r1,#3
 bhi 1f
 adr r2,masks
 ldrb r2,[r2,r1]
 ldr r0,[sp,#12]
 tst r0,r2
 beq next2
1: ldrb r0,[r8,#-13]
 b back2
masks: .byte 1,2,4,0x44           @ conditions cured by effects 0x13..0x16
 .set back1,0x088434E8
 .set back2,0x08843730
 .set next2,0x08843518
