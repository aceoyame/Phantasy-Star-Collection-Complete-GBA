@ PSIII NAMES: two texts that do not pass through the translated text routines.
 .syntax unified
 .thumb
@ 1. opening scroll, "The names of Orakio and Laya" (letter fetch at 0x080E6E54)
 .section .jump7,"ax"
 .align 2
 ldr r1,1f
 bx r1
1: .word scroll+1
@ 2. the first marriage choice, "I will marry Maia." (text pointer set at 0x080D0944)
 .section .jump8,"ax"
 .align 2
 ldr r0,1f
 bx r0
1: .word marry+1
 .section .new7,"ax"
 .align 2
 .thumb_func
scroll:                          @ r0 = 0x03004000; r1 r2 are set again after the return
 ldr r5,[r0,#0x20]
 ldrb r6,[r5]
 ldr r1,=0x08132A0A             @ the y of Laya
 cmp r5,r1
 bne 1f
 ldr r1,=0x0E003FDD
 ldrb r2,[r1]
 cmp r2,#1
 bne 1f
 ldrb r2,[r1,#1]
 cmp r2,#0xA4
 bne 1f
 movs r6,#0x69                  @ Laia
1: strb r6,[r0]
 subs r0,r5,#1
 ldr r1,=0x080E6E5D
 bx r1
 .ltorg
 .section .new8,"ax"
 .align 2
 .thumb_func
marry:                           @ r1 = 0x03004000, text pointer at +0x20; r2 r3 are free
 ldr r0,=0x08130969
 ldr r2,[r1,#0x20]
 cmp r0,r2
 bne 1f
 ldr r0,=0x0E003FDD
 ldrb r2,[r0]
 cmp r2,#1
 bne 1f
 ldrb r2,[r0,#1]
 cmp r2,#0xA4
 bne 1f
 ldr r0,=line
 str r0,[r1,#0x20]
1: ldr r0,=0x02006549
 str r0,[r1,#0x24]
 movs r0,#0x80
 lsls r0,r0,#8
 ldr r2,=0x080D094D
 bx r2
 .ltorg
 .byte 0xfc                       @ texts run towards lower addresses: "I'll marry Marlena.|I will marry Lena."
 .ascii ".aneL"
 .byte 0x1f
 .ascii "yrram"
 .byte 0x1f
 .ascii "lliw"
 .byte 0x1f,0x49,0xf8
 .ascii ".anelraM"
 .byte 0x1f
 .ascii "yrram"
 .byte 0x1f
 .ascii "ll'"
line: .byte 0x49
 .align 2
