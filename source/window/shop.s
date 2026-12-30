@ shop.s - where the shop's routine calls shop.c.

 .section .text
 .arm
 .align 2

@ 08C99EFC, the shop's picture is ready (shop.c).  The routine keeps the shop's number in [sp,#24], the chosen row in [sp,#20]
@ and, in r8, 0 on BUY / SELL; [fp,#4] is where it will go back to.  lr leads back into it.
 .global shop_picture_entry
shop_picture_entry:
 ldr r0,[sp,#24]
 ldr r1,[sp,#20]
 mov r2,r8
 ldr r3,[fp,#4]
 ldr r12,=shop_picture
 bx r12
 .global shop_first_choice_entry
shop_first_choice_entry:
 ldr r12,=shop_first_choice
 bx r12

@ Instead of the inn's calls of 088532FC.
 .global inn_picture_entry
inn_picture_entry:
 mov r0,lr
 ldr r12,=inn_picture
 bx r12

@ IV-03: EQUIP stat arrow (08CBBFA8).  Genesis $F8/$66 (loc_69E28) sets H-flip bit 11 (0x0800);
@ the GBA port dropped it, turning the right arrow into a left arrow.
 .global equip_arrow_entry
equip_arrow_entry:
 ldr r2,[sp,#36]
 orr r2,r2,#0x0800
 nop @ patched by __init__.py to b 0x08CBBFAC

@ The random/debug fight at 08C80300 is ARM, called through the Thumb map
@ wrapper on both lanes. On ARM7TDMI an ARM pop into PC stays in ARM mode.
@ This small interworking return shares the existing common veneer space.
 .arm
 .align 2
 .global fight_return_entry
fight_return_entry:
 pop {r4,r5,lr}
 bx lr
