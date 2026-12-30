#!/usr/bin/env python3
"""Writes ps2_places.h, the list for WARP ANYWHERE in Phantasy Star II.

    python3 gen_ps2_places.py

The arrival points in ps2_places.json were read from the running game: {place: [[place it is entered from, y, x], ...]}.
Where the game's own point is a bad one, "chosen_by_hand" says where the party arrives.
"""
import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
MOTAVIA, DEZORIS = 0x00, 0x03

# name, map numbers in the order of the floors, names of the floors (one name = counted upwards from there)
UP = "1F"
PLACES = [
    ("MOTA", [MOTAVIA], None), ("DEZO", [DEZORIS], None),
    ("PASEO", [0x04], None), ("ARIMA", [0x05], None), ("OPUTA", [0x06], None), ("ZEMA", [0x07], None),
    ("KUERI", [0x08], None), ("PIATA", [0x09], None), ("AUKBA", [0x0A], None), ("ZOSA", [0x0B], None),
    ("RYUON", [0x0C], None),
    ("NORTH BRIDGE", [0x0D], None), ("OPUTA TUNNEL", [0x0E], None), ("WEST BRIDGE", [0x0F], None),
    ("SOUTH TUNNEL", [0x40], None),
    ("SHURE", [0x17, 0x18, 0x19, 0x1A], UP), ("NIDO TOWER", [0x1B, 0x1C, 0x1D], UP),
    ("BIO LAB", [0x33, 0x32, 0x34, 0x35], ["1F", "B1", "2F", "3F"]),
    ("RORON", [0x23, 0x22, 0x20, 0x21, 0x1E, 0x1F], ["1F", "B1", "B2 W", "B2 E", "B3 W", "B3 E"]),
    ("SEA", [0x12], None), ("UZO ISLAND", [0x13], None),
    ("CLIMATROL", list(range(0x36, 0x3E)), UP), ("CONTROL TOWER", [0x3E, 0x3F], UP),
    ("RED DAM", [0x29, 0x28, 0x2A], ["1F", "2F", "B1"]), ("YELLOW DAM", [0x24, 0x25, 0x26, 0x27], UP),
    ("BLUE DAM", list(range(0x2B, 0x30)), UP), ("GREEN DAM", [0x30, 0x31], UP),
    ("GAIRA", [0x41, 0x42], ["A", "B"]), ("SKURE", [0x02, 0x01], ["B1", "B2"]),
    ("CREVICE", [0x16, 0x15, 0x14], ["1", "2", "3"]), ("ESPER MANSION", [0x11, 0x10], UP),
    ("MENOBE", [0x48, 0x49, 0x4A, 0x4B], UP),
    ("GUARON", [0x53, 0x54, 0x55, 0x58, 0x56, 0x59, 0x57, 0x5A, 0x5B, 0x5C, 0x5F, 0x5D, 0x60, 0x5E, 0x61, 0x62], UP),
    ("IKUTO", [0x52, 0x51, 0x50, 0x4F, 0x4E, 0x4D, 0x4C], ["1F", "B1", "B2", "B3", "B4", "B5", "B6"]),
    ("NAVAL", list(range(0x43, 0x48)), UP), ("NOAH", [0x63, 0x64], ["1", "2"]),
]
LAST_PLACE = 0x64


def arrival_point(data, place, previous_floor):
    """(y, x): from the floor before, or from the open land."""
    if str(place) in data["chosen_by_hand"]:
        return data["chosen_by_hand"][str(place)]
    entrances = data["arrivals"].get(str(place))
    if not entrances:
        return 0x100, 0x100
    wanted = (previous_floor,) if previous_floor is not None else (MOTAVIA, DEZORIS)
    fitting = [entrance for entrance in entrances if entrance[0] in wanted] or entrances
    return fitting[0][1:3]


def main():
    with open(os.path.join(HERE, "ps2_places.json"), encoding="utf-8") as json_file:
        data = json.load(json_file)
    numbers = sorted(number for _, floors, _ in PLACES for number in floors)
    assert numbers == list(range(LAST_PLACE + 1)), "a map is missing or there twice"

    out = ["/* Made by gen_ps2_places.py: the places of Phantasy Star II for WARP ANYWHERE. */", "",
           "struct Ps2Place {", "    const char *name;",
           "    u16 number, y, x;                                     /* map number, arrival point */", "};", "",
           "static const struct Ps2Place ps2_places[] = {"]
    for name, floors, floor_names in PLACES:
        for i, number in enumerate(floors):
            floor = "" if floor_names is None else f" {i + 1}F" if floor_names == UP else " " + floor_names[i]
            y, x = arrival_point(data, number, floors[i - 1] if i else None)
            out.append(f'    {{ "{name}{floor}", 0x{number:02x}, 0x{y:x}, 0x{x:x} }},')
    out += ["};", "enum { PS2_PLACES = sizeof ps2_places / sizeof *ps2_places };"]
    with open(os.path.join(HERE, "ps2_places.h"), "w", encoding="ascii") as header:
        header.write("\n".join(out) + "\n")


if __name__ == "__main__":
    main()
