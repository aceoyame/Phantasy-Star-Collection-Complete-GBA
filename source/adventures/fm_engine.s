@ fm_engine.s - the FM sound chip YM2612 for the text adventures: one slot of 228 samples (1/60 second at 13,618 Hz).
@
@ The same as fm_model/fm_model.c, bit for bit; read that file first, it says what is computed and why.  This one is about
@ doing it in time: up to six channels with four operators each, in about a tenth of the processor.
@
@ The way through the file
@     ta_slot     one slot.  Cuts it into blocks of up to 64 samples at the key-ons, applies the register writes before each
@     chan, op    envelopes of the four operators of one channel: volume at the start and at the end of the block
@     route       which operators are heard, and with that the "jobs" of the channel (table from fm_tables.py)
@     nw ... mW   the loops, one per kind of job: n = not modulated, m = modulated; w = write, r = add raw, a = add to the
@                 mix, W = first one in the mix
@     feedback    operator 1 that modulates itself: another wave table instead of the sine; chaos: very deep feedback
@     output      the mix to the two 8 bit rings that the sound hardware plays
@     writes      register writes (the names of the chip's manual)
@     special ... the rarer turns of the envelope
@
@ Everything runs in fast memory, in the rooms of fm_engine.ld.  The state of the chip is struct Ym in fm_model.h; the numbers
@ in brackets like [r11,#176] are offsets in it (channel: 176 algorithm, 177 feedback, 178 outputs, 179 latch).
.syntax unified
.cpu arm7tdmi
.arm
.equ RINGA, 0x06014000
.equ RINGB, 0x02024100
.equ BIAS, 0x200000            @ silence in the mix buffer: 256 output steps
@ frame
.equ F_SINE, 0
.equ F_MASKN,4
.equ F_DC,   8
.equ F_CH,   12
.equ F_RECIP,16
.equ F_TAB,  20
.equ F_C0,   24
.equ F_N,    28
.equ F_POS,  32
.equ F_EV,   36
.equ F_TS,   40
.equ F_END,  44
.equ F_SH,   48
.equ F_WP,   52
.equ FRAME,  56

.section .main,"ax"
.global ta_slot
ta_slot:                       @ r0 = timestamp shift
 push {r4-r11,lr}
 sub sp,sp,#FRAME
 ldr r4,ym
 cmp r0,#7
 movhi r0,#0
 str r0,[sp,#F_SH]
 ldr r8,sine
 str r8,[sp,#F_SINE]
 ldrb r1,[r4,#1096]
 cmp r1,#1
 ldrne r12,firstp
 movne lr,pc
 bxne r12
 ldr r3,events                 @ 0x02027878: number of register writes in this slot
 ldr r1,[r3]
 cmp r1,#256
 movhi r1,#256
 ldr r5,evwords
 add r1,r5,r1,lsl #2
 str r1,[sp,#F_END]
 sub r7,r5,#0x400              @ timestamps
 ldr r2,ring
 ldr r2,[r2,#32]
 str r2,[sp,#F_WP]
 mov r6,#0
block:                         @ r5 next event, r7 its timestamp, r6 position. Find the end r10 and the events to apply now.
 add r10,r6,#64
 cmp r10,#228
 movhi r10,#228
 ldr lr,[sp,#F_END]
 ldr r11,[sp,#F_SH]
 ldr r12,scale
 mov r8,r5
 mov r9,r7
 mvn r3,#0
scan:
 cmp r8,lr
 bhs apply
 ldrh r0,[r9],#2
 mov r0,r0,lsl r11
 mul r0,r12,r0
 mov r0,r0,lsr #18             @ output position / 4
 cmp r0,r3
 movne r3,r0
 movne r2,r8                   @ first event at this position
 cmp r10,r0,lsl #2
 bls apply
 ldr r1,[r8],#4
 mov r1,r1,lsl #14
 mov r1,r1,lsr #18             @ register << 4 | key bits
 sub r1,r1,#0x280
 sub r1,r1,#1
 cmp r1,#15
 bhs scan
 cmp r6,r0,lsl #2              @ key-on: starts a 16-sample block
 bhs 1f
 mov r10,r0,lsl #2             @ later in this block: cut here, leave its group for the next one
 mov r8,r2
 b apply
1: add r10,r6,#16
 cmp r10,#228
 movhi r10,#228
 b scan
apply:
 str r10,[sp,#F_POS]
 sub r10,r10,r6
 str r10,[sp,#F_N]
 bl writes
 ldr r10,[sp,#F_N]
 str r5,[sp,#F_EV]
 str r7,[sp,#F_TS]
@ envelope clock and per-block constants
 ldr r1,[r4,#1088]
 mul r2,r1,r10
 ldr r1,[r4,#1084]
 add r1,r1,r2,lsr #6
 mov r2,r1,lsr #16             @ envelope ticks in this block
 sub r1,r1,r2,lsl #16
 str r1,[r4,#1084]
 ldr r3,[r4,#1080]
 str r3,[sp,#F_C0]
 add r3,r3,r2
 str r3,[r4,#1080]
 ldr r0,recips
 ldr r3,[r0,r10]
 add r0,sp,#F_DC
 stmia r0,{r2,r4}              @ ticks, first channel
 str r3,[sp,#F_RECIP]
 rsb r1,r10,#256
 mov r1,r1,lsl #24
 orr r1,r1,#0x3fc
 orr r1,r1,#0x002
 str r1,[sp,#F_MASKN]
 ldr r1,tabfirst
 str r1,[sp,#F_TAB]
 mov r11,r4
 mov r10,r2
 mov lr,r3
 b chan

@ ---------------------------------------------------------------- envelopes of one channel
nextch:
 add r0,sp,#F_DC
 ldmia r0,{r10,r11,lr}
nextch2:
 add r11,r11,#180
 str r11,[sp,#F_CH]
 tst r11,#0x400                @ only the address behind channel 6 has this bit
 bne rendered
chan:                          @ r10 = ticks, r11 = channel, lr = 2^33/n
 ldr r1,[r11,#176]
 movs r1,r1,lsl #1             @ bit 31: all four operators dead
 bcs nextch2
 and r1,r1,#14
 adr r2,thrtab
 ldr r9,[r2,r1,lsl #1]         @ audibility thresholds, operator 1 first
 add r12,r11,#16
 mov r8,#0x10000000            @ sentinel: carries out after four operators
op:
 ldmia r12,{r0-r5}
 movs r5,r5
 bne special
 movs r4,r4,lsr #16            @ rate
 beq steady
 mov r1,r1,ror #26             @ sustain level << 27 | attenuation 10.12
decay:                         @ C clear
 mla r7,r4,r10,r1
 mov r6,r7,lsl #5              @ attenuation << 17
 tst r2,#2
 cmpeq r6,r7,lsr #5
 bcs cross
range:
 cmp r6,#0x07e00000
 bcs clamp
gain:
 and r3,r3,#0x00ff0000
 add r6,r6,r3,lsl #4           @ + total level
 mov r4,r6,lsr #16
 and r4,r4,#0x7e
 adr r5,gmant
 ldrh r4,[r5,r4]
 mov r6,r6,lsr #23
 mov r2,r4,lsr r6
 mov r3,r7,ror #6
 subs r4,r2,r0
 smullne r5,r1,lr,r4
 sub r1,r1,r4,asr #31
 moveq r1,#0
 sub r5,r12,#8
 stmia r5,{r0-r3}              @ start, step, target, attenuation
 orr r0,r0,r2
audible:
 cmp r0,r9,lsr #24
 mov r9,r9,lsl #8
 bcc quiet
 adcs r8,r8,r8
 add r12,r12,#40
 bcc op
 b route
steady:
 mov r1,#0
 stmdb r12,{r0,r1}
 b audible
quiet:                         @ inaudible, but may come back: keep its phase
 ldr r1,[r12,#-16]
 ldr r2,[r12,#-12]
 ldr r3,[sp,#F_N]
 mla r1,r2,r3,r1
 str r1,[r12,#-16]
dead:
 adds r8,r8,r8
 add r12,r12,#40
 bcc op
 b route
.include "fm_tables_fast.inc"      @ thrtab, gmant: computed by fm_tables.py
.align 2

@ ---------------------------------------------------------------- operator jobs of one channel
route:                         @ r8 = audible operators, operator 1 in bit 3
 ldr r2,[r11,#176]
 ldr r1,[sp,#F_TAB]
 mov r3,#0
 and r0,r2,#0x600
 cmp r0,#0x600                 @ feedback 6 or 7: maybe one of the three filtered instruments
 and r0,r2,#7
 beq tonekey
pick:
 add r1,r1,r0,lsl #6
 ldr r12,[r1,r8,lsl #2]        @ up to four jobs: operator step | variant
 cmp r12,#0
 tstne r2,#0x00ff0000
 beq silent
 mov r0,r11
 ldmia sp,{r8,r9}
 orr r9,r9,r3,lsl #10
 b nextjob
silent:                        @ nothing reaches the output: loud modulators still move their phases
 movs r8,r8
 beq deadchk
 add r12,r11,#120
 ldr r3,[sp,#F_N]
1: movs r8,r8,lsr #1
 ldrcs r0,[r12]
 ldrcs r1,[r12,#4]
 mlacs r0,r1,r3,r0
 strcs r0,[r12]
 sub r12,r12,#40
 bne 1b
 b nextch2
deadchk:
 ldr r0,[r11,#36]
 ldr r1,[r11,#76]
 ldr r2,[r11,#116]
 ldr r3,[r11,#156]
 cmp r0,#1
 cmpeq r1,#1
 cmpeq r2,#1
 cmpeq r3,#1
 bne nextch2
 ldrb r0,[r11,#179]
 orr r0,r0,#0x80
 strb r0,[r11,#179]
 b nextch2

.macro MODPAIR
 ldmia r1!,{r10,r11}
 add r3,r4,r10,lsl #6
 and r3,r9,r3,lsr #22
 ldrsh r3,[r8,r3]
 add r4,r4,r5
 mul r10,r3,r6
 add r3,r4,r11,lsl #6
 and r3,r9,r3,lsr #22
 ldrsh r3,[r8,r3]
 add r4,r4,r5
 mul r11,r3,r6
 add r6,r6,r7
.endm
.macro RAWPAIR
 and r3,r9,r4,lsr #22
 ldrsh r3,[r1,r3]
 add r4,r4,r5
 mul r10,r3,r6
 and r3,r9,r4,lsr #22
 ldrsh r3,[r1,r3]
 add r4,r4,r5
 mul r11,r3,r6
 add r6,r6,r7
.endm
.macro ADDMIX
 ldmia r2,{r3,lr}
 add r3,r3,r10,asr #8
 add lr,lr,r11,asr #8
 stmia r2!,{r3,lr}
.endm
.macro ADDRAW
 ldmia r2,{r3,lr}
 add r3,r3,r10
 add lr,lr,r11
 stmia r2!,{r3,lr}
.endm
.macro NEWMIX
 add r10,lr,r10,asr #8
 add r11,lr,r11,asr #8
 stmia r2!,{r10,r11}
.endm
.macro LOOP to,step=4          @ the sample count runs up in the top byte of r12, jobs stay below it
 adds r12,r12,#\step<<24
 bcc \to
.endm
@ r0 operator, r1 source or waveform, r2 destination, r4 phase, r5 increment, r6 gain, r7 gain step, r8 sine, r9 mask|256-n
nW: mov lr,#BIAS
1: RAWPAIR
 NEWMIX
 LOOP 1b,2
 b done
mr: MODPAIR
 ADDRAW
 LOOP mr,2
 b done
nr: RAWPAIR
 ADDRAW
 LOOP nr,2
 b done
na: RAWPAIR
 ADDMIX
 LOOP na,2
 b done
mW: tst r12,#0x04000000            @ odd multiple of four samples: enter in the middle
 subne r12,r12,#0x04000000
 mov lr,#BIAS
 bne 2f
1: MODPAIR
 NEWMIX
 MODPAIR
 NEWMIX
2: MODPAIR
 NEWMIX
 MODPAIR
 NEWMIX
 LOOP 1b,8
 b done
mw: tst r12,#0x04000000            @ odd multiple of four samples: enter in the middle
 subne r12,r12,#0x04000000
 bne 2f
1: MODPAIR
 stmia r2!,{r10,r11}
 MODPAIR
 stmia r2!,{r10,r11}
2: MODPAIR
 stmia r2!,{r10,r11}
 MODPAIR
 stmia r2!,{r10,r11}
 LOOP 1b,8
 b done
nw: tst r12,#0x04000000            @ odd multiple of four samples: enter in the middle
 subne r12,r12,#0x04000000
 bne 2f
1: RAWPAIR
 stmia r2!,{r10,r11}
 RAWPAIR
 stmia r2!,{r10,r11}
2: RAWPAIR
 stmia r2!,{r10,r11}
 RAWPAIR
 stmia r2!,{r10,r11}
 LOOP 1b,8
 b done
ma: tst r12,#0x04000000            @ odd multiple of four samples: enter in the middle
 subne r12,r12,#0x04000000
 bne 2f
1: MODPAIR
 ADDMIX
 MODPAIR
 ADDMIX
2: MODPAIR
 ADDMIX
 MODPAIR
 ADDMIX
 LOOP 1b,8
done:
 str r4,[r0]
nextjob:
 ands r3,r12,#0xff
 beq chdone
 and r11,r9,#0xff000000
 orr r12,r11,r12,lsr #8
 and r11,r3,#0xc0
 add r0,r0,r11,lsr #1
 add r0,r0,r11,lsr #3
 and r3,r3,#0x3f
 ldmia r0,{r4-r7}
 add r3,pc,r3,lsl #2
 ldmia r3,{r1,r2,pc}
jobs:                          @ entry 0 is never used by a job: literals
ym: .word YM
sine: .word SINE
tabadd: .word prog_add
 .word SINE,BUFA,nw
 .word SINE,BUFB,nw
 .word SINE,BUFA,nr
 .word SINE,BUFB,nr
 .word SINE,MIX,na
 .word SINE,MIX,nW
 .word nw,BUFA,feedback
 .word na,MIX,feedback
 .word nW,MIX,feedback
 .word BUFA,BUFB,mw
 .word BUFB,BUFA,mw
 .word BUFA,BUFA,mw
 .word BUFB,BUFA,mr
 .word BUFA,MIX,ma
 .word BUFB,MIX,ma
 .word BUFA,MIX,mW
 .word BUFB,MIX,mW
feedback:                      @ r1 = loop: feed it the waveform of the chip's feedback loop at this depth
 mov lr,r1
 ldrb r11,[r0,#168]
 ldrh r3,[r0,#20]
 ldrb r10,[r0,#30]
 mov r1,r8
 cmp r11,#0
 moveq pc,lr
 mov r11,r11,lsl #6
 add r11,r11,#6
 sub r11,r11,r3,lsr #6
 sub r11,r11,r10,lsl #3        @ depth, 1/16 rows
 cmp r11,#336
 bge chaos
 movs r11,r11,asr #4
 ldrpl r1,fbtab
 addpl r1,r1,r11,lsl #10
 mov pc,lr
chdone:
 ands r3,r9,#0xc00
 bne filter
mixed:
 ldr r1,tabadd
 str r1,[sp,#F_TAB]
 b nextch
rendered:
 ldr r1,[sp,#F_TAB]
 ldr r0,tabfirst
 cmp r0,r1
 bleq fill
 bl output
 ldr r4,ym
 add r0,sp,#F_POS
 ldmia r0,{r5,r7,r8}           @ position, next event, its timestamp
 mov r6,r5
 mov r5,r7
 mov r7,r8
 cmp r6,#228
 bcc block
 ldr r8,[sp,#F_END]            @ writes stamped behind the last sample
 bl writes
 ldr r0,ring
 ldr r1,[sp,#F_WP]
 str r1,[r0,#32]
 ldr r1,[r0,#4]
 add r1,r1,#228
 str r1,[r0,#4]
 str r1,[r0,#40]
 ldr r1,[r0]
 add r1,r1,#1
 str r1,[r0]
 add sp,sp,#FRAME
 pop {r4-r11,lr}
 bx lr
firstp: .word first
events: .word 0x02027878
evwords: .word 0x0203a650
ring: .word 0x02025714
scale: .word 56601
recips: .word recip
tabfirst: .word prog_first
fbtab: .word FBTAB

.section .f1,"ax"
output:                        @ mix buffer to both 8-bit rings: 9-bit samples, low bit on channel B
 ldr r0,mixp
1: ldr r1,[sp,#F_WP]
 ldr r2,[sp,#F_N]
 push {lr}
 subs lr,r1,#0x200
 movcc r3,#0x200               @ the first 512 bytes are mirrored behind the ring
 movcs r3,#0x1200
 mov lr,lr,lsr #31
 sub r3,r3,r1
 cmp r3,r2
 movhi r3,r2
 sub r2,r2,r3
 str r2,[sp,#F_N+4]
 mov r7,r3
 add r3,r1,r3
 cmp r3,#0x1200
 moveq r3,#0
 str r3,[sp,#F_WP+4]
 adr r12,oconst
 ldmia r12,{r2,r8,r9,r10,r11,r12}
 add r1,r12,r1
2: ldmia r0!,{r3-r6}
 cmp r3,r2
 cmpcc r4,r2
 cmpcc r5,r2
 cmpcc r6,r2
 bcs clip
3: mov r3,r3,lsr #13
 mov r5,r5,lsr #13
 orr r3,r3,r5,lsl #16
 mov r4,r4,lsr #13
 mov r6,r6,lsr #13
 orr r4,r4,r6,lsl #16
 and r5,r8,r3,lsr #1
 and r6,r8,r4,lsr #1
 orr r5,r5,r6,lsl #8
 and r3,r3,r9
 and r4,r4,r9
 add r3,r5,r3
 add r3,r3,r4,lsl #8
 eor r5,r5,r10
 eor r3,r3,r10
 str r5,[r1,r11]
 str r3,[r1],#4
 cmp lr,#0
 bne mirror
4: subs r7,r7,#4
 bgt 2b
 pop {lr}
 ldr r2,[sp,#F_N]
 cmp r2,#0
 bne 1b
 mov pc,lr
mirror:
 add r4,r1,#0x1200
 str r3,[r4,#-4]
 add r4,r4,r11
 str r5,[r4,#-4]
 b 4b
clip:
.irp r,r3,r4,r5,r6
 cmp \r,#0
 movlt \r,#0
 cmp \r,r2
 subge \r,r2,#1
.endr
 b 3b
oconst: .word 511<<13,0x00ff00ff,0x00010001,0x80808080,RINGA-RINGB,RINGB
fill:                          @ silence in the mix buffer
 ldr r1,mixp
 ldr r2,[sp,#F_N]
 mov r4,#BIAS
 mov r5,r4
1: stmia r1!,{r4,r5}
 subs r2,r2,#2
 bgt 1b
 mov pc,lr
mixp: .word MIX
.section .f0,"ax"
@ Three instruments have partials far above the output rate. Their carriers are summed raw in buffer A and
@ the folded treble is reduced: y=lp+d/2 (or 3d/4), lp+=d/4, d=x-lp. lp lives above the feedback byte.
tonekey:                       @ r0 = algorithm, r1 = program table, r2 = algorithm|feedback<<8|pan<<16
 ldrb r4,[r11,#33]             @ operator 1 multiple
 orr r4,r4,r2,lsl #16
 adr r5,keys
 ldmia r5,{r5,r6,r7}
 cmp r4,r5
 moveq r3,#1
 moveq r0,#8
 cmp r4,r6
 moveq r3,#1
 moveq r0,#9
 cmp r4,r7
 moveq r3,#2
 moveq r0,#9
 b pick
keys: .word 0x0704000f,0x07010002,0x06010001
filter:                        @ r3 = type << 10
 mov r12,r3
 ldr r1,[sp,#F_TAB]
 ldr r0,first1
 cmp r0,r1
 bleq fill
 ldr r11,[sp,#F_CH]
 ldr r7,[r11,#168]
 bic r7,r7,#0xff
 ldr r0,bufa
 ldr r1,mixt
 cmp r12,#0x800
 and r12,r9,#0xff000000
 beq 2f
1: ldmia r0!,{r3-r6}
.irp r,r3,r4,r5,r6
 sub r10,\r,r7
 add \r,r7,r10,asr #1
 add r7,r7,r10,asr #2
.endr
 ldmia r1,{r8,r10,r11,lr}
 add r8,r8,r3,asr #8
 add r10,r10,r4,asr #8
 add r11,r11,r5,asr #8
 add lr,lr,r6,asr #8
 stmia r1!,{r8,r10,r11,lr}
 adds r12,r12,#0x04000000
 bcc 1b
 b 3f
2: ldmia r0!,{r3-r6}
.irp r,r3,r4,r5,r6
 sub r10,\r,r7
 sub \r,\r,r10,asr #2
 add r7,r7,r10,asr #2
.endr
 ldmia r1,{r8,r10,r11,lr}
 add r8,r8,r3,asr #8
 add r10,r10,r4,asr #8
 add r11,r11,r5,asr #8
 add lr,lr,r6,asr #8
 stmia r1!,{r8,r10,r11,lr}
 adds r12,r12,#0x04000000
 bcc 2b
3: ldr r11,[sp,#F_CH]
 ldrb r0,[r11,#168]
 bic r7,r7,#0xff
 orr r0,r0,r7
 str r0,[r11,#168]
 b mixed
first1: .word prog_first
bufa: .word BUFA
mixt: .word MIX

@ ---------------------------------------------------------------- register writes
.section .f3,"ax"
writes:                        @ apply events r5..r8 (timestamp pointer r7 follows). r4 = YM; uses r0-r3, r6, r9-r12
 cmp r5,r8
 moveq pc,lr
 ldr r3,[r5],#4                @ port << 16 | register << 8 | data
 add r7,r7,#2
 mov r1,r3,lsl #14             @ port at the top
 cmp r1,#0x80000000
 bhs writes                    @ not the YM2612
 and r0,r3,#0xff
 mov r2,r3,lsl #16
 mov r2,r2,lsr #28             @ register group
 cmp r2,#3
 blo global
 and r1,r3,#0x300
 cmp r1,#0x300
 beq writes
 mov r1,r1,lsr #8
 tst r3,#0x10000
 addne r1,r1,#3
 rsb r12,r1,r1,lsl #4
 add r12,r12,r12,lsl #1
 add r12,r4,r12,lsl #2         @ channel
 and r1,r3,#0xc00
 cmp r2,#10
 bhs chregs
 mov r11,r12
 and r9,r1,#0x400              @ operators come in the order S1 S3 S2 S4
 and r1,r1,#0x800
 add r12,r12,r9,lsr #4
 add r12,r12,r9,lsr #6
 add r12,r12,r1,lsr #6
 add r12,r12,r1,lsr #8
 mov r3,#1
 cmp r2,#4
 beq level
 bcc multiple
 cmp r2,#8
 beq release
 bhi writes                    @ 90: SSG-EG is not used by these games
 and r1,r0,#0x1f               @ 50 60 70: attack, decay, sustain rate
 add r9,r12,r2
 strb r1,[r9,#21]
 cmp r2,#5
 moveq r1,r0,lsr #6
 strbeq r1,[r12,#31]           @ key scale
 strb r3,[r12,#37]
 b writes
level:
 and r1,r0,#0x7f
 strb r1,[r12,#30]
 strb r3,[r12,#37]
 b writes
release:
 and r1,r0,#15
 strb r1,[r12,#29]
 mov r1,r0,lsr #4
 cmp r1,#15
 moveq r1,#31
 mov r1,r1,lsl #5
 strh r1,[r12,#22]
 strb r3,[r12,#37]
 b writes
multiple:
 mov r1,r0,lsr #4
 and r1,r1,#7
 and r0,r0,#15
 orr r1,r1,r0,lsl #8
 strh r1,[r12,#32]
 ldrh r0,[r11,#172]
 ldrb r1,[r11,#174]
 ldrb r2,[r11,#175]
 mov r9,r0,lsl r1
 mov r11,#1
 b increments
chregs:                        @ r1 = register & 0x0c, r2 = 10 or 11 (or more: ignored)
 cmp r1,#0x400
 bhi writes
 beq 1f
 cmp r2,#10
 beq freq
 cmp r2,#11
 bne writes
 and r1,r0,#7                  @ B0: algorithm, feedback
 strb r1,[r12,#176]
 mov r1,r0,lsr #3
 and r1,r1,#7
 strb r1,[r12,#177]
 str r1,[r12,#168]
 b writes
1: cmp r2,#10
 andeq r1,r0,#0x3f             @ A4: block and high frequency bits
 strbeq r1,[r12,#179]
 cmp r2,#11
 andeq r1,r0,#0xc0             @ B4: output enable
 strbeq r1,[r12,#178]
 b writes
freq:                          @ A0
 ldrb r1,[r12,#179]
 and r2,r1,#7
 orr r0,r0,r2,lsl #8
 strh r0,[r12,#172]
 mov r1,r1,lsr #3
 and r1,r1,#7
 strb r1,[r12,#174]
 mov r2,r0,lsr #7
 subs r2,r2,#6
 movmi r2,#0
 cmp r2,#3
 movgt r2,#3
 orr r2,r2,r1,lsl #2           @ key code
 mov r9,r0,lsl r1
 ldrb r3,[r12,#175]
 cmp r3,r2
 beq 1f
 strb r2,[r12,#175]
 mov r3,#1
 strb r3,[r12,#37]
 strb r3,[r12,#77]
 strb r3,[r12,#117]
 strb r3,[r12,#157]
1: mov r11,#4
increments:                    @ phase steps of r11 operators from r12: r9 = fnum << block, r2 = key code
 mov r9,r9,lsr #1
 ldr r6,[r4,#1092]
 ldr r10,detunes
 add r10,r10,r2,lsl #2
1: ldrh r1,[r12,#32]           @ detune | multiple << 8
 mov r0,r9
 ands r3,r1,#3
 beq 2f
 ldrb r3,[r10,r3]
 tst r1,#4
 addeq r0,r0,r3
 subne r0,r0,r3
2: mov r0,r0,lsl #15
 movs r1,r1,lsr #8
 moveq r0,r0,lsr #16
 movne r3,r0,lsr #15
 mulne r0,r3,r1
 mov r0,r0,lsl #12
 umull r1,r3,r6,r0
 mov r3,r3,lsl #4
 orr r3,r3,r1,lsr #28
 str r3,[r12,#4]
 add r12,r12,#40
 subs r11,r11,#1
 bne 1b
 b writes
detunes: .word detune
global:                        @ registers below 0x30, port 0 only
 tst r3,#0x10000
 bne writes
 mov r2,r3,lsl #16
 mov r2,r2,lsr #24
 cmp r2,#0x2b
 moveq r1,r0,lsr #7
 addeq r2,r4,#1024
 strbeq r1,[r2,#73]
 cmp r2,#0x28
 bne writes
 and r1,r0,#3                  @ 28: key on/off
 cmp r1,#3
 beq writes
 tst r0,#4
 addne r1,r1,#3
 rsb r12,r1,r1,lsl #4
 add r12,r12,r12,lsl #1
 add r12,r4,r12,lsl #2
 movs r11,r0,lsr #4
 ldrbne r2,[r12,#179]          @ the channel lives again
 bicne r2,r2,#0x80
 strbne r2,[r12,#179]
 ldrb r9,[r12,#175]
 mov r10,#4
1: movs r11,r11,lsr #1
 ldrb r1,[r12,#25]
 bcc 3f
 cmp r1,#0
 bne 2f
 mov r2,#0x100                 @ key on: attack from the current level, phase 0
 strh r2,[r12,#24]
 str r1,[r12]
 mov r3,#1
 strb r3,[r12,#37]
 ldrb r2,[r12,#26]
 cmp r2,#0
 beq 2f
 ldrb r0,[r12,#31]
 eor r0,r0,#3
 mov r0,r9,lsr r0
 add r0,r0,r2,lsl #1
 cmp r0,#62
 strhhs r1,[r12,#20]           @ instant attack
 strbhs r3,[r12,#24]
 b 2f
3: cmp r1,#0
 movne r2,#3                   @ key off
 strhne r2,[r12,#24]
 movne r2,#1
 strbne r2,[r12,#37]
2: add r12,r12,#40
 subs r10,r10,#1
 bne 1b
 b writes

@ ---------------------------------------------------------------- less frequent envelope paths
cross:                         @ sustain level reached: hold it exactly, new rate from the next block
 mov r5,#2
 strb r5,[r12,#8]
 mov r5,#1
 strb r5,[r12,#21]
 mov r5,r1,lsl #5
 mov r5,r5,lsr #22
 mov r4,r1,lsr #27
 cmp r5,r4
 movls r6,r4,lsl #22
 movls r7,r4,lsl #27
 orrls r7,r7,r4,lsl #17
 b range
clamp:                         @ silent until the next key-on
 mov r5,#1
 strb r5,[r12,#20]
 mov r7,r7,lsr #27
 mov r7,r7,lsl #27
 orr r7,r7,#0x003fc000
 mov r6,#0x08000000
 b gain
special:                       @ dead, or parameters/state changed
 cmp r5,#1
 moveq r9,r9,lsl #8
 beq dead
 and r6,r2,#0xff               @ 0 attack 1 decay 2 sustain 3 release
 add r7,r12,r6
 ldrb r7,[r7,#10]
 cmp r6,#3
 moveq r7,r7,lsl #1
 addeq r7,r7,#1
 movs r7,r7,lsl #1
 ldrbne r5,[r11,#175]
 movne r4,r3,lsr #24
 eorne r4,r4,#3
 addne r7,r7,r5,lsr r4
 cmp r7,#63
 movhi r7,#63
 mov r1,r1,ror #26
 and r5,r7,#3
 add r5,r5,#4
 cmp r6,#0
 beq attack
 mov r4,r7,lsr #2
 mov r4,r5,lsl r4
 mov r4,r4,lsr #2
 cmp r7,#2
 movcc r4,#0
 cmp r4,#0x8000
 movhi r4,#0x8000
 strh r4,[r12,#18]
 mov r5,#0
 str r5,[r12,#20]
 cmn r4,#0                     @ clears C
 b decay
attack:                        @ r5 increments per 8 events, r7 rate: the chip's own steps
 mov r2,r1,lsl #5
 mov r2,r2,lsr #17
 cmp r7,#62
 movcs r2,#0
 bcs 3f
 cmp r7,#2
 bcc 3f
 mov r7,r7,lsr #2
 rsbs r7,r7,#11
 rsbmi r6,r7,#0
 movmi r5,r5,lsl r6
 movmi r7,#0
 ldr r6,[sp,#F_C0]
 add r4,r6,r10
 mov r6,r6,lsr r7
 rsb r4,r6,r4,lsr r7
 mul r7,r6,r5
 and r7,r7,#7
1: subs r4,r4,#1
 bmi 3f
 add r7,r7,r5
 movs r6,r7,lsr #3
 and r7,r7,#7
 beq 1b
 mla r6,r2,r6,r6
 add r6,r6,#15
 subs r2,r2,r6,lsr #4
 bgt 1b
 mov r2,#0
3: cmp r2,#0
 moveq r5,#1
 strbeq r5,[r12,#8]
 mov r7,r1,lsr #27
 mov r7,r7,lsl #27
 orr r7,r7,r2,lsl #12
 mov r6,r2,lsl #17
 b gain
@ ---------------------------------------------------------------- rare paths
.section .f3,"ax"
chaos:                         @ deep feedback behaves as noise: iterate the chip's loop. r2 = destination, lr = loop for its kind
 adr r3,kinds
 ldmia r3,{r1,r3}
 cmp lr,r1                     @ first writer of the mix: start from silence
 ldreq pc,chaosfirst
chaos2:
 subs lr,lr,r3                 @ 0: plain write, else add to the mix
 ldrb r1,[r0,#168]
 sub r1,r1,#3
 ldr r11,[r0,#160]
 ldr r10,[r0,#164]
2: add r3,r10,r11
 add r3,r4,r3,lsl r1
 and r3,r9,r3,lsr #22
 ldrsh r3,[r8,r3]
 add r4,r4,r5
 mul r10,r3,r6
 add r3,r10,r11
 add r3,r4,r3,lsl r1
 and r3,r9,r3,lsr #22
 ldrsh r3,[r8,r3]
 add r4,r4,r5
 mul r11,r3,r6
 add r6,r6,r7
 cmp lr,#0
 stmiaeq r2!,{r10,r11}
 blne chaosmix
 adds r12,r12,#0x02000000
 bcc 2b
 str r11,[r0,#160]
 str r10,[r0,#164]
 b done
kinds: .word nW,nw
chaosfirst: .word chaosfill
.section .f1b,"ax"
chaosmix:                      @ (lr stays nonzero: it is the return address)
 ldr r3,[r2]
 add r3,r3,r10,asr #8
 str r3,[r2],#4
 ldr r3,[r2]
 add r3,r3,r11,asr #8
 str r3,[r2],#4
 mov pc,lr
.section .rom,"ax"
chaosfill:
 mov r10,#BIAS
 mov r1,r2
 mov r11,r9,lsr #24            @ 256 - n
1: str r10,[r1],#4
 add r11,r11,#1
 cmp r11,#256
 bne 1b
 ldr pc,1f
1: .word chaos2
first:                         @ first slot after a game starts. r4 = YM
 push {lr}
 mov r0,r4
 ldr r1,rate
 ldr r12,init
 mov lr,pc
 bx r12
 mov r0,r4
 mov r1,#0xff00
 mov r2,#6
1: strh r1,[r0,#20]            @ attenuation is 10.6 here
 strh r1,[r0,#60]
 strh r1,[r0,#100]
 strh r1,[r0,#140]
 add r0,r0,#180
 subs r2,r2,#1
 bne 1b
 pop {lr}
 bx lr
rate: .word 13618
init: .word 0x0920dc20
.include "fm_tables_slow.inc"      @ recip, prog_first, prog_add, detune: computed by fm_tables.py
