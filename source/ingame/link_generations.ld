/* link_generations.ld - as link.ld, with the rooms for Script: Generations.  Where the code of the menus goes.  install.py checks that it fits (CODE_START, NEAR_START, BANK_FUNCTION there). */
SECTIONS
{
    /* the bank function of the 8-bit engine, replaced in place */
    .bank8in 0x086CFE88 : { *(.bank8in) }

    /* zeros between two routines of the original GBA collection */
    .near 0x08045A50 : { *(.near) }

    /* constants of the long lists: behind the room for the pictures of Nei's story (art/psc_art.py, AREAS) */
    .lists 0x08B92600 : { *ps4_travel*.o(.rodata*) *ps2_nei_tools*.o(.text* .rodata*) *(.nei) }

    /* Script: Generations, GENERATIONS_ROOMS in install.py: the texts, and the code */
    .gen 0x08B47500 : { *(.rodata.gen_a_mark) *(.rodata.gen_first) }
    .map 0x08B2F270 : { *dungeon_map.o(.text .rodata*) }
    .mapui 0x08B54CB8 : { *(.text.map_extra) *(.people) }
    .gen2 0x08B5EB94 : { *ps1_menu.o(.text* .rodata*) }
    .gen3 0x08B2E47C : { *gen_ps2.o(.text* .rodata*) }
    .gen4 0x08B5BF10 : { *(.rodata.gen_tables) *(.menu_1) }
    .gen5 0x08B9E84C : { *(.rodata.gen_talks_1) *generations.o(.text* .rodata) *(.people_2) }
    .gen6 0x08B49A60 : { *(.rodata.gen_talks_2) *(.menu_2) }

    /* Phantasy Star III, Script: Improved: IMPROVED_ROOM in install.py, the list is written by ps3_improved.py */
    .improved 0x09247B00 : { *ps3_improved.o(.text* .rodata*) }
    improved = 0x09247F00;


    /* the old cartridge image of PSIV: 68000 code that nothing reads any more (cartridge addresses 18000h to 27000h) */
    .text 0x08B81160 : { *(.text*)*(.rodata*) *(.data*) }

    /* free work RAM; not available while PSIV runs, therefore ps4_*.c has no variables of its own */
    .bss 0x0203DF00 (NOLOAD) : { *(.bss*) *(COMMON) }

    /DISCARD/ : { *(.ARM.*) *(.comment) *(.note*) }
}
