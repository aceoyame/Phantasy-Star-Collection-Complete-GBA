SECTIONS {
    . = CODE_START;
    .text : { *entry.o(.text) *(.text*) *(.rodata*) *(.glue_7) *(.glue_7t) *(.v4_bx) }
    /DISCARD/ : { *(.comment) *(.ARM.*) *(.note*) }
    ASSERT(SIZEOF(.data) + SIZEOF(.bss) == 0, "no variables here: use SCREEN")
}
