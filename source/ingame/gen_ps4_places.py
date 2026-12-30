"""Writes ps4_places.h, the lists for WARP in Phantasy Star IV.

    python3 gen_ps4_places.py CARTRIDGE NAMES.txt > ps4_places.h

CARTRIDGE is the original image, NAMES.txt has the name of each map, one in each line ("PIATA HOUSE1").  Where the party arrives comes from
the ways out of all maps, for a few from the beginnings of story events (ps4_places.json next to this file)."""
import json
import os
import re
import sys

MAP_POINTERS, MAPS, END, INTO_MEMORY = 0x100000, 417, 0xFFFF, 0xFFFE
WORLDS = {0: "MOTAVIA", 1: "DEZOLIS", 2: "RYKROS"}
LONGEST = 22
SHORTER = {"ACADEMY PRINCIPAL OFFICE": "PRINCIPAL'S OFFICE", "ACADEMY NEAR BASEMENT": "ACADEMY, BY THE STAIRS", "STRIP CLUB DRESSING ROOM": "CLUB DRESSING ROOM"}

# region: explanation, then its places: name, first map, last map (and more pairs)
REGIONS = [
    ("MOTAVIA TOWNS", ("Towns of the desert", "planet, and their houses."), [
        ("PIATA", 0x10, 0x1C), ("MILE", 0x1D, 0x23), ("ZEMA", 0x24, 0x2A), ("KRUP", 0x39, 0x3F), ("MOLCUM", 0x40, 0x40), ("TONOE", 0x41, 0x4A),
        ("NALYA", 0x4B, 0x53), ("AIEDO", 0x54, 0x67), ("KADARY", 0x68, 0x72), ("MONSEN", 0x73, 0x7A), ("TERMI", 0x7B, 0x80),
        ("UZO", 0xE0, 0xE5), ("TORINCO", 0xE6, 0xEB)]),
    ("MOTAVIA DUNGEONS", ("Caves, forts and machines", "of Motavia."), [
        ("BIRTH VALLEY", 0x2B, 0x2D), ("PASSAGEWAY", 0x81, 0x81, 0xDA, 0xDB), ("ZIO FORT", 0x82, 0x8B), ("LADEA TOWER", 0x8C, 0x91),
        ("ISLAND CAVE", 0x92, 0x98), ("SOLDIERS TEMPLE", 0x99, 0x9A), ("VALLEY MAZE", 0x9B, 0xA1, 0xD8, 0xD9), ("BIO PLANT", 0xA2, 0xAD),
        ("WRECKAGE", 0xAE, 0xB6), ("MACHINE CENTER", 0xB7, 0xB9), ("PLATE SYSTEM", 0xBA, 0xBE), ("SPACEPORT", 0xBF, 0xBF),
        ("NURVUS", 0xD7, 0xD7, 0xCC, 0xD3, 0xD5, 0xD6), ("VAHAL FORT", 0xC8, 0xCB), ("MONSEN CAVE", 0xEC, 0xEC), ("RAPPY CAVE", 0xED, 0xED)]),
    ("DEZOLIS TOWNS", ("Towns of the ice planet,", "and their houses."), [
        ("TYLER", 0x120, 0x125), ("ZOSA", 0x126, 0x12C), ("MEESE", 0x12D, 0x134), ("JUT", 0x136, 0x143), ("RYUON", 0x144, 0x14B),
        ("RAJA TEMPLE", 0x14C, 0x14C), ("RESHEL", 0x14D, 0x157)]),
    ("DEZOLIS DUNGEONS", ("Caves, temples and towers", "of Dezolis."), [
        ("SPACEPORT", 0xD4, 0xD4), ("HANGAR", 0x15F, 0x15F), ("CLIM CENTER", 0xC0, 0xC3), ("WEAPON PLANT", 0xC4, 0xC7), ("MYST VALE", 0x158, 0x15C),
        ("ELSYDEON CAVE", 0x15D, 0x15E), ("GUMBIOUS", 0x160, 0x165), ("ESP MANSION", 0x166, 0x16D), ("INNER SANCTUARY", 0x16E, 0x16F),
        ("GARUBERK TOWER", 0x199, 0x19F)]),
    ("SPACE", ("Satellites and the castle", "that flies in space."), [
        ("ZELAN", 0x18C, 0x18E), ("KURAN", 0x18F, 0x198), ("AIR CASTLE", 0x1A0, 0x1A0, 0x170, 0x18B)]),
    ("RYKROS", ("The fifth planet and its", "towers."), [
        ("LE ROOF ROOM", 0xF0, 0xF0), ("SILENCE TEMPLE", 0xF1, 0xF1), ("STRENGTH TOWER", 0xF2, 0xF6), ("COURAGE TOWER", 0xF7, 0xFB),
        ("ANGER TOWER", 0xFC, 0xFE)]),
    ("THE EDGE", ("The way to the last", "battle."), [("THE EDGE", 0x100, 0x108)]),
]


class Cartridge:
    def __init__(self, data):
        self.data = data

    def word(self, at):
        return self.data[at] << 8 | self.data[at + 1]

    def ways_out_of(self, number):
        """(next map, x, y, direction); the record of a map begins with lists of pictures and other things."""
        word, data = self.word, self.data
        at = word(MAP_POINTERS + 4 * number) << 16 | word(MAP_POINTERS + 4 * number + 2)
        if not MAP_POINTERS < at < 0x200000:
            return
        at += 2
        while word(at) < 0x8000:
            at += 6
        at += 2
        while word(at) < 0x8000 or word(at) == INTO_MEMORY:
            at += 8 if word(at) == INTO_MEMORY else 6
        at += 2
        while word(at) != END:
            at += 6
        at += 8
        for _ in range(2):
            at += 2 if data[at + 1] else 10
        while word(at) != END:
            at += 4
        at += 2
        while data[at] != 0xFF:
            at += 1
        at = at + 2 & ~1
        for _ in range(2):
            while word(at) != END:
                yield word(at + 4), data[at + 6], data[at + 7], data[at + 8]
                at += 10
            at += 2


def short(name, place):
    """PIATA HOUSE1 in the list of PIATA: HOUSE 1"""
    first = place.split()[0]
    if name.startswith(place):
        name = name[len(place):].strip()
    elif name.startswith(first + " ") or re.match(first + r"\d", name):
        name = name[len(first):].strip()
    name = SHORTER.get(name, name)
    name = re.sub(r"([A-Z]{2,})(\d)", r"\1 \2", name)
    name = re.sub(r"(\b[BF]\d)([A-Z]{3,})", r"\1 \2", name)
    name = re.sub(r"^(\d)([A-Z]{2,})", r"\1 \2", name)
    return (name or "ENTRANCE")[:LONGEST]


def main():
    with open(sys.argv[1], "rb") as image:
        cartridge = Cartridge(image.read())
    with open(sys.argv[2], encoding="ascii") as text:
        names = text.read().split("\n")[:MAPS]
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "ps4_places.json"), encoding="ascii") as text:
        from_events = {int(number): place for number, place in json.load(text).items()}
    place_of = {number: name for _, _, places in REGIONS for name, *ranges in places
                for first, last in zip(ranges[::2], ranges[1::2]) for number in range(first, last + 1)}
    arrivals, near = {}, {world: {} for world in WORLDS}
    for number in range(MAPS):
        for target, x, y, facing in cartridge.ways_out_of(number):
            if target in WORLDS and place_of.get(number) == "PIATA" and target:
                continue                                   # a scene, nobody walks there
            if target in WORLDS and number in place_of:
                near[target].setdefault(place_of[number], (x, y, facing))
            elif target < MAPS:
                arrivals.setdefault(target, (x, y, facing))
    for number, place in from_events.items():
        arrivals.setdefault(number, tuple(place))

    out = ["/* Made by gen_ps4_places.py: the places of Phantasy Star IV for WARP. */", "", "static const struct Place places[] = {"]
    groups, regions, count = [], [], 0

    def add(name, number, place):
        nonlocal count
        out.append(f'    {{ "{name}", 0x{number:03X} | {place[2]} << 10, {place[0]}, {place[1]} }},')
        count += 1

    for world, planet in WORLDS.items():
        first = count
        for name, place in near[world].items():
            add(f"NEAR {name}", world, place)
        if count > first:
            groups.append((planet, first, count - first))
    regions.append(("OUTSIDE", ("On the map of a planet,", "beside a town or dungeon."), 0, len(groups)))
    for region, explanation, places in REGIONS:
        first_group = len(groups)
        for name, *ranges in places:
            first = count
            for start, last in zip(ranges[::2], ranges[1::2]):
                for number in range(start, last + 1):
                    if number in arrivals and not names[number].startswith("NULL"):
                        add(short(names[number], name), number, arrivals[number])
            if count > first:
                groups.append((name, first, count - first))
        regions.append((region, explanation, first_group, len(groups) - first_group))
    out += ["};", "", "static const struct Group { const char *name; u16 first, count; } groups[] = {"]
    out += [f'    {{ "{name}", {first}, {size} }},' for name, first, size in groups]
    out += ["};", "", "static const struct Region { struct Ps4Row row; u8 first, count; } regions[] = {"]
    out += [f'    {{ {{ "{name}", HELP("{text[0]}"), HELP("{text[1]}") }}, {first}, {size} }},' for name, text, first, size in regions]
    most = max(size for _, _, size in groups)
    out += ["};", "", f"enum {{ REGIONS = {len(regions)}, MOST_ROWS = {max(most, max(r[3] for r in regions))} }};"]
    print("\n".join(out))


main()
