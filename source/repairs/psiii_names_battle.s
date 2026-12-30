@ PSIII NAMES, party names in the battle window (hook inside 0x0905D774; NAMES checked, r5 = the four letters).
@ Rhys, Laya and Gwyn were translated here; the later heroes were not.
 .syntax unified
 .thumb
 .section .jump6,"ax"
 .align 2
 ldr r6,1f
 bx r6
1: .word p3bat+1
 .section .new6,"ax"
 .align 2
 .thumb_func
p3bat:
 push {r0-r3}
 ldr r0,=0x0944A6C0             @ eleven English names
 movs r1,#0
1: ldr r2,[r0]
 cmp r2,r5
 beq 2f
 adds r0,#4
 adds r1,#1
 cmp r1,#11
 bne 1b
 pop {r0-r3}
 ldr r6,=0x0905D8A1             @ Maia, Sean, Wren: as before
 bx r6
2: cmp r1,#2                       @ Laya, Gwyn: as before
 beq 3f
 cmp r1,#3
 beq 3f
 lsls r2,r1,#2
 adds r1,r2
 ldr r5,=names+4
 adds r5,r1                     @ first letter; the text runs towards lower addresses
 pop {r0-r3}
 str r5,[sp,#0x30]
 ldr r6,=0x0905D935
 bx r6
3: pop {r0-r3}
 ldr r6,=0x0905D861
 bx r6
 .ltorg
names:
 .byte 0xfc
 .ascii "nieK"
 .byte 0xfc
 .ascii "enaL"
 .byte 0xfc
 .ascii "aiaL"
 .byte 0xfc
 .ascii "aiaL"
 .byte 0xfc,0xfc
 .ascii "naD"
 .byte 0xfc
 .ascii "nnyL"
 .byte 0xfc
 .ascii "nnaL"
 .byte 0xfc
 .ascii "niuF"
 .byte 0xfc
 .ascii "anuL"
 .byte 0xfc
 .ascii "niuR"
 .byte 0xfc
 .ascii "nioN"
 .align 2
