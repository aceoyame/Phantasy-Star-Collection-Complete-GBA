@ Gaiden: LD A,R.  The engine has no refresh register; it answered with the cycles left in the current slice (and the sound
@ timer).  Gaiden asks once per step, always at the same moment of a frame, so the answer was always 32..63 or 82/83, never
@ below the encounter rate of 15: no random battle ever started.  Now the guest frame number and the cycle position are
@ mixed into seven evenly distributed bits, as the register gives on the Game Gear.  No state, no writes.
 .syntax unified
 .arm
 .section .j12,"ax"
 b rnd                           @ 0x08C96A18, inside the branch taken for Gaiden only
 nop
 nop
 nop
 .section .newc,"ax"
rnd:
 ldr r0,=0x0203E004              @ guest frames
 ldr r0,[r0]
 ldr r1,=0x9E3779B1
 mla r7,r0,r1,r6                 @ + cycle position
 eor r7,r7,r7,lsr #16
 ldr r1,=0x85EBCA6B
 mul r0,r7,r1
 eor r0,r0,r0,lsr #13
 ldr r1,=0xC2B2AE35
 mul r7,r0,r1
 lsr r7,r7,#25
 b 0x08C96A28
