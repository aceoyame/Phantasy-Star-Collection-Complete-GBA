/* save_menu.ld - the save menu is spread over three free rooms (see saves.py) */
SECTIONS
{
    .b 0x0920E160 : { *(.rodata*) *(.text.window_*) }
    .c 0x09211100 : { *(.hook) *(.text.show*) *(.text.draw_*) }
    .a 0x0920E710 : { *(.text .text.*) }
    /DISCARD/ : { *(.ARM*) *(.comment) *(.data*) *(.bss*) }
}
