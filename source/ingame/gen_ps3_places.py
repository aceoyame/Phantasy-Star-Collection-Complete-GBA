#!/usr/bin/env python3
"""Writes ps3_places.h, the list for WARP ANYWHERE in Phantasy Star III.

    python3 gen_ps3_places.py ROM.gba          (any ROM of the collection)

The arrival points come from the game's own table of exits: a place is entered as from the map that is named with it.
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
EXIT_TABLE = 0x102327                         # file offset; stored backwards: the entry of map m is at EXIT_TABLE - m

# name, map, the map it is entered from
PLACES = [
    ("LANDEN", 90, 0), ("LANDEN CASTLE", 60, 90), ("LANDEN DUNGEON", 120, 60), ("YAATA", 92, 0), ("ILAN", 94, 0),
    ("SATERA CASTLE", 62, 0), ("LANDEN CAVE", 122, 0),
    ("HAZATAK", 98, 2), ("ARIDIA CAVE", 128, 2), ("WEATHER TOWER 1", 56, 2), ("WEATHER TOWER 2", 58, 56),
    ("LAYA'S PALACE", 186, 2),
    ("RYSEL", 96, 4), ("AGOE", 100, 4), ("AGOE CASTLE", 66, 100), ("SHUSORAN", 102, 4), ("SHUSORAN CASTLE", 68, 114),
    ("SHUSORAN DUNGEON", 134, 102), ("CILLE", 104, 4), ("CILLE CASTLE", 70, 136), ("CILLE DUNGEON", 136, 104),
    ("SAGE ISLE", 584, 4),
    ("TECHNA", 454, 6), ("TECHNA CASTLE", 82, 454), ("TECHNA DUNGEON", 172, 82), ("ENDORA", 456, 6), ("LENSOL", 458, 6),
    ("LENSOL CASTLE", 72, 458), ("LENSOL DUNGEON", 168, 72),
    ("MYSTOKE", 476, 10), ("MYSTOKE CASTLE", 420, 476), ("MYSTOKE DUNGEON", 174, 420), ("NEW MOTA", 482, 10),
    ("DIVISIA SOUTH", 478, 12), ("DIVISIA NORTH", 890, 12), ("DIVISIA CASTLE", 422, 478), ("DIVISIA DUNGEON", 176, 422),
    ("AERONE", 480, 12), ("AERONE DUNGEON", 496, 480), ("REBEL CAVE", 492, 12),
    ("DAHLIA", 18, 498), ("DAHLIA INSIDE", 498, 18), ("AZURA", 20, 502), ("AZURA INSIDE", 502, 20),
    ("SKYHAVEN", 606, 578), ("SKYHAVEN DUNGEON", 578, 606), ("LASHUTE", 604, 576), ("LASHUTE DUNGEON", 576, 604),
    ("WORLD LANDEN", 0, 90), ("WORLD ARIDIA", 2, 98), ("WORLD AQUATICA", 4, 96), ("WORLD DRACONIA", 6, 456),
    ("WORLD TERMINUS", 8, 2), ("WORLD FRIGIDIA", 10, 476), ("WORLD ELYSIUM", 12, 480),
    ("LANDEN-AQUATICA", 44, 0), ("ARIDIA-AQUATICA", 46, 2), ("LANDEN-ARIDIA", 48, 0), ("ARIDIA-DRACONIA", 504, 2),
    ("ARIDIA-FRIGIDIA", 506, 2), ("LANDEN-ELYSIUM", 508, 0),
]
LAYAS_PALACE = 186                            # the table leads into the whirlpool: the party arrives one step below it
BESIDE_THE_WHIRLPOOL = (1376, 584, 34, 10)
LONGEST_NAME = 16


def exits_of(rom, map_number):
    """The exits of a map: (target map, x, y, view x, view y)."""
    def u16(at):
        return struct.unpack_from("<H", rom, at)[0]

    def s16(at):
        return struct.unpack_from("<h", rom, at)[0]

    group = EXIT_TABLE - map_number
    group -= s16(group - 1)
    count, entry, exits = s16(group - 1) + 1, group - 2, []
    for _ in range(count):                    # 16 bytes: x and y of the exit, map, x and y of the arrival, 2 free, view y, x
        exits.append((u16(entry - 5), u16(entry - 7), u16(entry - 9), rom[entry - 12], rom[entry - 13]))
        entry -= 16
    return exits


def main():
    with open(sys.argv[1], "rb") as rom_file:
        rom = rom_file.read()
    out = ["/* Made by gen_ps3_places.py from the game's exit table: the places of Phantasy Star III for WARP ANYWHERE. */", "",
           "struct Ps3Place {", f"    char name[{LONGEST_NAME + 1}];",
           "    u8 view_x, view_y;                                    /* the upper left corner of the picture */",
           "    u16 map, x, y;                                        /* where the hero stands */", "};", "",
           "static const struct Ps3Place ps3_places[] = {"]
    for name, map_number, entered_from in PLACES:
        assert len(name) <= LONGEST_NAME, name
        x, y, view_x, view_y = next(entry[1:] for entry in exits_of(rom, entered_from) if entry[0] == map_number)
        if map_number == LAYAS_PALACE:
            x, y, view_x, view_y = BESIDE_THE_WHIRLPOOL
        out.append(f'    {{ "{name}", {view_x}, {view_y}, {map_number}, {x}, {y} }},')
    out += ["};", "enum { PS3_PLACES = sizeof ps3_places / sizeof *ps3_places };"]
    with open(os.path.join(HERE, "ps3_places.h"), "w", encoding="ascii") as header:
        header.write("\n".join(out) + "\n")


if __name__ == "__main__":
    main()
