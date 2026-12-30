.syntax unified
.arm
@ Enter by B at 08CAC3F8 after the existing battle mode and cache guards.
@ Only handle exact measured page 18/10 40-byte and page 4 64-byte crops.
 cmp r2,#64
 beq rajago
 cmp r2,#40
 bne original
 ldr r3, source
 sub r4,r0,r3
 ldr r5, extent
 cmp r4,r5
 blo bounds
 ldr r3, flash_source
 sub r4,r0,r3
 cmp r4,r5
 bhs original
bounds:
 ldr r5, destination
 add r5,r5,r4
 cmp r5,r1
 bne original
 tst r4,#15
 bne original
 @ The modular inverse of 15 converts a multiple of 240 to its row.
 mov r4,r4,lsr #4
 ldr r5,inverse
 mul r6,r5,r4
 cmp r6,#46
 bhs original
 mov ip,r1
 ldr r5,flash_source
 cmp r3,r5
 beq flash
 @ Existing page 18 table points at the complete decoded row.
 ldr r4,table
 add r4,r4,r6,lsl #3
 ldr r1,[r4,#4]
 add r1,r1,#100
 b finish
flash:
 @ Page 10 stores only the 40-byte immutable crop per row.
 ldr r5,flash_data
 add r6,r6,r6,lsl #2
 add r1,r5,r6,lsl #3
 b finish
rajago:
 ldr r3, rajago_source
 sub r4,r0,r3
 ldr r5,rajago_extent
 cmp r4,r5
 bhs original
 ldr r5,rajago_destination
 add r5,r5,r4
 cmp r5,r1
 bne original
 tst r4,#15
 bne original
 mov r4,r4,lsr #4
 ldr r5,inverse
 mul r6,r5,r4
 cmp r6,#57
 bhs original
 mov ip,r1
 ldr r5,rajago_a
 cmp r6,#32
 blo rajago_copy
 sub r6,r6,#32
 ldr r5,rajago_b
rajago_copy:
 add r1,r5,r6,lsl #6
 @ Exact 64-byte aligned source & destination already passed the guards.
 @ The inherited memcpy selects this same DMA3 path; skip its size/alignment checks.
 mov r0,ip
 sub sp,fp,#28
 pop {r4-r11,lr}
 ldr pc,copy_dma
finish:
 mov r0,ip
 sub sp,fp,#28
 pop {r4-r11,lr}
 ldr pc,copy
original:
 mov r3,#4000
 ldr pc,resume
source: .word 0x08c53340
flash_source: .word 0x08c08340
destination: .word 0x0202c5e4
extent: .word 46*240
inverse: .word 0xeeeeeeef
copy: .word 0x08cb0c88
resume: .word 0x08cac3fc
table: .word ROW_TABLE
flash_data: .word FLASH_DATA
rajago_source: .word 0x08bcf4e4
rajago_destination: .word 0x0202bb88
rajago_extent: .word 57*240
rajago_a: .word RAJAGO_A
rajago_b: .word RAJAGO_B
copy_dma: .word 0x08cb0ce0
