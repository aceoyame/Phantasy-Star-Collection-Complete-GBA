/* link.ld - the order of what source/window consists of.  __init__.py says where it goes: CODE_START. */
SECTIONS
{
    .text CODE_START : {
        *(.text.battle_entries)
        *(.text*) *(.rodata*)
        /* the fast routines; the copies may read a little too far */
        . = ALIGN(4); tile_code = .;  *(.fast.tiles)  tile_end = .;
        . = ALIGN(4); map_code = .;   *(.fast.map)    map_end = .;
        . = ALIGN(4); draw_code = .;  *(.fast.draw)   draw_end = .;
        . = ALIGN(4); row_code = .;   *(.fast.row)    . = ALIGN(4); row_end = .;
        . = ALIGN(4); people_code = .; *(.fast.people) . = ALIGN(4); people_end = .;
        . += 4 * 64;
        /* the fast room of the fights: the first part always, then the second part or the third */
        . = ALIGN(4); fight_code = .; *(.fast.fight.first) *(.fast.fight)
        . = ALIGN(4); other_code = .; *(.fast.other)  . = ALIGN(4); other_code_end = .;
        wide_code = .;                *(.fast.wide)   . = ALIGN(4); wide_code_end = .;
    }
    ASSERT(tile_end - tile_code <= 4 * 80, "unpack_tiles is longer than TILE_CODE_WORDS")
    ASSERT(map_end - map_code <= 4 * 160, "unpack_map is longer than MAP_CODE_WORDS")
    ASSERT(draw_end - draw_code <= 4 * 176, "draw_layer is longer than DRAW_CODE_WORDS")
    ASSERT(row_end - row_code <= 4 * 280, "draw_row_of_cells is longer than FAST_WORDS")
    ASSERT(people_end - people_code <= 4 * 160, "draw_person is longer than PEOPLE_WORDS")
    ASSERT(other_code_end - fight_code <= 4 * 444, "the fast routines of the fights are longer than FAST_ROOM_WORDS")
    ASSERT(other_code - fight_code + wide_code_end - wide_code <= 4 * 444, "the fast routines of the wide fights are longer than FAST_ROOM_WORDS")
    /DISCARD/ : { *(.ARM.*) *(.comment) *(.note*) *(.data*) *(.bss*) }
}
