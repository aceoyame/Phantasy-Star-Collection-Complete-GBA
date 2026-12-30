/* link.ld - where the code of the menus goes.  install.py checks that it fits (CODE_START, NEAR_START, BANK_FUNCTION there). */
SECTIONS
{
    /* the bank function of the 8-bit engine, replaced in place */
    .bank8in 0x086CFE88 : { *(.bank8in) }

    /* zeros between two routines of the original GBA collection */
    .near 0x08045A50 : { *(.near) }

    /* constants of the long lists: behind the room for the pictures of Nei's story (art/psc_art.py, AREAS) */
    .lists 0x08B92600 : { *ps4_travel*.o(.rodata*) *ps2_nei_tools*.o(.text* .rodata*) *(.nei) }

    .map 0x08B2F270 : { *dungeon_map.o(.text .rodata*) }
    .mapui 0x08B54CB8 : { *(.text.map_extra) }
    .ps1menu 0x08B5EB94 : { *ps1_menu.o(.text* .rodata*) }

    /* the old cartridge image of PSIV: 68000 code that nothing reads any more (cartridge addresses 18000h to 27000h) */
    .text 0x08B81160 : { *(.text*) *(.rodata*) *(.data*) }

    /* free work RAM; not available while PSIV runs, therefore ps4_*.c has no variables of its own */
    .bss 0x0203DF00 (NOLOAD) : { *(.bss*) *(COMMON) }

    /DISCARD/ : { *(.ARM.*) *(.comment) *(.note*) }
}
