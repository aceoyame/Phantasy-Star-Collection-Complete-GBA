@ psiv_sound_blocks.s - from one block of sound to the next without a tick
@
@ The sound driver of IV mixes blocks of 528 samples, one for each picture, alternately into two buffers.  At the end of a block an
@ interrupt (timer 1) lets DMA 1 go on in the other buffer.  The interrupt may come late: 150 samples, for example, when a window opens
@ and the whole picture is copied.  That does no harm, because behind each block stands a copy of the next one; the new address only has
@ to be the place that has been reached.  DMA 1 fetches 16 samples at a time, so the question is how often it has done so since the
@ block began:  once more after 1 to 3 samples, depending on the machine (1 in VBA-M and therefore in Delta, 3 in mGBA), then every 16.
@ The old code took 2 for that.  If the interrupt came 1 sample late, Delta played 16 samples twice, and left out 16 at the next block:
@ a tick, heard now and then while walking and when menus opened.
@
@ Now we wait until 6 to 13 samples (or 16, 32 ... more) have passed; then all machines agree.  Usually that takes 6 samples, one percent
@ of the time.

 .syntax unified
 .arm
 .section .part,"ax"

@ 09EF1AB0 (runs at 03005A00): r0 = 040000A0, r12 = FDF0h, the value with which timer 1 begins, r14 = number of the new buffer
 mov r3,#0x630                          @ length of a buffer
 ldr r2,[pc,#0x98]                      @ 020243BC, the buffers (constant at 03005AA4)
 mla r4,lr,r3,r2
1: ldrh r2,[r0,#0x64]                   @ timer 1 counts samples
 subs r2,r2,r12
 movlo r2,#6
 sub r1,r2,#6
 and r1,r1,#15
 cmp r1,#7
 bls 2f
 subs r3,r3,#1                          @ never wait forever, if the timer stands still
 bne 1b
2: mov r1,#0
 strh r1,[r0,#0x26]                     @ stop DMA 1
 bic r2,r2,#15
 add r1,r4,r2
 add r1,r1,#32
 mov r0,r0
 mov r0,r0
 str r1,[r0,#0x1C]                      @ its new address; the old code goes on here and starts it again
