/* speed.ld - the code of speed.py: free room between the tables of the FM engine and the save menu */
SECTIONS
{
    . = 0x09210A40;
    .text : { *(.text.first) *(.text*) *(.rodata*) }
    /DISCARD/ : { *(.ARM*) *(.comment) *(.data*) *(.bss*) }
}
