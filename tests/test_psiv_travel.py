"""Phantasy Star IV: DEBUG > TRAVEL > WARP reaches the place that was chosen; the option MAP WARP: a town is chosen on the map; and
the thing MAP, which shows that map."""
import os
import re

from psc import games

PORTABLE = True                               # the portable version can do this, too

HEADER = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "source", "ingame", "ps4_places.h")
TELEPIPE, THE_MAP = 0x84, 0x8C
PLANETS = 3                                   # maps 0 to 2
FIRST_TOWNS = 0xFF80                          # Piata and the next eight have been visited


def read_places():
    """The lists of ps4_places.h: [region: [group: [(map, x, y)]]], x and y in units of eight dots"""
    with open(HEADER, encoding="ascii") as header:
        text = header.read()
    places, rest = text.split("groups[] = {")
    groups, regions = rest.split("regions[] = {")
    maps = [(int(number, 16), 2 * int(x), 2 * int(y))
            for number, x, y in re.findall(r'\{ "[^"]*", (0x\w+) \| \d+ << 10, (\d+), (\d+) \}', places)]
    groups = [maps[int(first):int(first) + int(count)] for first, count in re.findall(r'", (\d+), (\d+) \}', groups)]
    return [groups[int(first):int(first) + int(count)] for first, count in re.findall(r"\}, (\d+), (\d+) \}", regions)]


def run(report, rom_path):
    check_warp(report, rom_path)
    check_map(report, rom_path)


def check_warp(report, rom_path):
    game = games.PhantasyStar4.at_field(rom_path)
    if games.build_kind(rom_path) == "P":
        game.set_finished(True)  # Exercise the unlocked route on a cleared player save.
    console = game.console
    game.spend_some_money()
    game.set_ram(0xF101, b"\x08")                              # the principal has confessed: the party may leave Piata
    field = console.state()

    def place():
        return tuple(int.from_bytes(game.ram(address, 2), "big") for address in (0xEC28, 0xC030, 0xC034))

    for region, groups in enumerate(read_places()):
        for group, places in enumerate(groups):
            row = len(places) // 2
            number, x, y = places[row]
            console.restore(field)
            game.warp(region, group, row if len(places) > 1 else None)
            arrived = []
            for _ in range(24):                               # a scene may lead on from there
                console.run(20)
                arrived.append(place())
            name = f"WARP, list {region}, {group}, {row}"
            report.check(number in (a[0] for a in arrived),
                         f"{name} leads to map {number:X}, not {arrived[-1][0]:X}")
            if number == 0xA8:
                report.equal(arrived[-1], (0xA8, 512, 352), "Bio Plant must stay in B2 PART 2")
            if number < PLANETS:                              # here the party must stand where the list says
                report.equal(arrived[-1], (number, 8 * x, 8 * y), f"{name}: the place on the planet")


CAMP = "R"                                                    # the party's menu


def check_map(report, rom_path):
    """The Telepipe with MAP WARP: the third town is Zema; B changes nothing."""
    game = games.PhantasyStar4.at_field(rom_path)
    if games.build_kind(rom_path) == "P":
        game.set_finished(True)  # Exercise the unlocked route on a cleared player save.
    console = game.console
    game.spend_some_money()
    game.set_ram(0xF100, b"\xFF" * 32)                         # no scene of the story
    game.warp(0, 0, 1)                                        # outside, Motavia, near Mile
    console.run(300)
    game.set_ram(0xF160, FIRST_TOWNS.to_bytes(2, "big") + bytes(6))
    game.set_ram(0xF410, bytes([TELEPIPE]) + bytes(7))
    game.set_options(warp=1)
    console.run(10)
    outside = console.state()
    for button, thing in (("B", TELEPIPE), ("A", 0)):
        console.restore(outside)
        console.press(CAMP, 4, 60)
        for _ in range(3):
            console.press("A", 4, 60)
        console.press("RIGHT", 4, 30)
        console.press("RIGHT", 4, 30)
        report.picture(console.screen(), "psiv_map_warp")
        console.press(button, 4, 200)
        report.equal(game.ram(0xF410)[0], thing, f"MAP WARP, {button}: the Telepipe")
        if button == "A":
            console.press("A", 4, 60)
            console.run(400)
            place = int.from_bytes(game.ram(0xC030, 2), "big") >> 3, int.from_bytes(game.ram(0xC034, 2), "big") >> 3
            report.equal(place, (0xC6, 0xA6), "MAP WARP: the party stands at Zema")

    console.restore(outside)                                  # the thing MAP
    game.set_ram(0xF410, bytes([THE_MAP]) + bytes(7))
    console.press(CAMP, 4, 60)
    for _ in range(3):                                        # ITEM, MAP, USE
        console.press("A", 4, 60)
    report.picture_soon(console, "psiv_map_item")
    console.press("B", 4, 90)
    report.equal(game.ram(0xF410)[0], THE_MAP, "the thing MAP stays in the bag")
