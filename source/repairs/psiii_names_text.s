@ PSIII NAMES: a party member's name read from the character record (text routine 0x0944A3A4, NAMES already checked).
@ Only Laya and Gwyn were translated here; Rhys and the later heroes kept their English names in menu headers, shops,
@ temples and messages.  Entry: r0 = the four letters, r4 = address of the letter wanted, r7 = address of the last one.
 .syntax unified
 .arm
 .section .jump5,"ax"
 b p3name
 .section .new5,"ax"
p3name:
 ldr r6,=0x0944A6C0          @ eleven English names, then the eleven Japanese ones
 mov r2,#11
1: ldr r1,[r6],#4
 cmp r1,r0
 beq 2f
 subs r2,r2,#1
 bne 1b
 ldr pc,=0x0944A54C          @ no other name: next record, as before
2: ldr r1,[r6,#0x28]
 sub r3,r4,r7
 lsl r3,r3,#3
 lsr r0,r1,r3
 and r0,r0,#0xff
 ldr pc,=0x0944A490          @ return this letter
 .ltorg
