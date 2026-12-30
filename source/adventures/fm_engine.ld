/* fm_engine.ld - where the parts of fm_engine.s live.  The rooms are in fm_engine.py. */
SINE  = 0x03003760;         /* one wave of the sine, 512 numbers (table of the first engine) */
YM    = 0x03005838;         /* the state of the chip, struct Ym in fm_model/fm_model.h */
BUFA  = 0x03003560;         /* the two buffers through which operators modulate each other, 64 numbers each */
BUFB  = 0x03003660;
MIX   = 0x03003b60;         /* the sum of all channels, 64 numbers */
FBTAB = 0x09213700;         /* the waves of an operator that modulates itself */

SECTIONS
{
    .f0   0x03000014 : { *(.f0) }
    .f1   0x03003c60 : { *(.f1) *(.f1b) }
    .main 0x03004af4 : { *(.main) }
    .f3   0x03005d80 : { *(.f3) }
    .rom  0x09210400 : { *(.rom) }
    /DISCARD/ : { *(.ARM.attributes) *(.text) *(.data) *(.bss) }
}
