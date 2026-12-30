"""Phantasy Star III, SCRIPT: IMPROVED: a man in a village tells every text of the other translation, in the lines that are expected."""
import os
import sys

import test_psiii_names as names_test
from psc import games
from psc.console import SAVE_MEMORY

PORTABLE = True

INGAME = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "source", "ingame")
sys.path += [INGAME, os.path.join(INGAME, "..", "portable")]
import ps3_improved                                        # noqa: E402

JAPANESE_NAMES = ("Kein", "Marlena", "Searren", "Lann", "Lynn", "Lane", "Laia", "Laia", "Luise", "Dan", "Shiin", "Noin", "Fuin", "Ruin",
                  "Luna", "Laian", "Laians")
LINE = 24


def set_script(console, is_new):
    bits = 4 if is_new else 0
    console.write(SAVE_MEMORY + 0x3FB0, bytes((*b"GEN\x01", bits, bits ^ 0xA5)))


def expected_lines(text, names):
    """The same rule as in ps3_improved.c."""
    lines = [""]
    for word in text.split(" "):
        out, capitals, letters = "", False, iter(word)
        for letter in letters:
            if letter == ps3_improved.CAPITALS:
                capitals = True
            elif letter in (ps3_improved.INSERTED_NAME, ps3_improved.INSERTED_NUMBER):
                next(letters)
                out += "#" * (6 if letter == ps3_improved.INSERTED_NAME else 3)
            elif letter < " ":
                name = (JAPANESE_NAMES if names else ps3_improved.NAMES)[ord(letter) - 1]
                out += name.upper() if capitals else name
                capitals = False
            else:
                out += letter
        if lines[-1] and len(lines[-1]) + 1 + len(out) > LINE:
            lines.append(out)
        else:
            lines[-1] += (" " if lines[-1] else "") + out
    return lines


def same(told, expected):
    """tell() leaves a line out that stood there already."""
    kept = []
    for line in expected:
        if line and line not in kept[-2:]:
            kept.append(line)
    return told == kept


def places_in_original(rom, image):
    """The portable version runs the original program: {distance in the GBA version: distance there}."""
    import ps3_texts
    gba, places = ps3_texts.GbaStory(rom), {}
    for address, _, copy in ps3_texts.pairs(gba, image):
        headers = ps3_texts.length_of_headers(gba.text(copy - ps3_texts.HEADER))
        for header in range(0, headers + 1, ps3_texts.HEADER):
            places[ps3_texts.GBA_STORY - copy + header] = address - headers + header - ps3_texts.HEADER - ps3_texts.STORY
    return places


def ways(rom, distance):
    """This text and those that the game may tell in its place: a flag of the story in front of each text leads to another one."""
    seen = []
    while distance not in seen:
        seen.append(distance)
        yield distance
        at = ps3_improved.STORY - distance - 0x08000000
        if rom[at - 2] == 0xFF:
            return
        distance = int.from_bytes(rom[at - 1:at + 1], "little")


def check_texts(report, rom_path, names, every):
    with open(rom_path, "rb") as rom_file:
        rom = rom_file.read()
    texts = dict(ps3_improved.read_texts())
    others = 0
    game = games.PhantasyStar3.at_field(rom_path)
    set_script(game.console, True)
    game.set_options(names=names)
    game.go_to(*names_test.VILLAGE)
    start = game.console.state()
    longest = 0
    places = places_in_original(rom, game.cartridge(0, 0xC0000)) if game.console.portable else {}
    for number, (distance, text) in enumerate(texts.items()):
        if number % every or ps3_improved.INSERTED_NAME in text or ps3_improved.INSERTED_NUMBER in text:
            continue
        game.console.restore(start)
        told = names_test.tell(game, places.get(distance, distance), most=60)
        if told[:1] == ["Select message scrolling"]:          # the man does not tell this one in the original, either
            continue
        possible = [expected_lines(texts[way], names) for way in ways(rom, distance) if way in texts]
        longest = max(longest, len(possible[0]))
        others += not same(told, possible[0])
        report.check(any(same(told, lines) for lines in possible), f"text {distance:X}, NAMES {names}: {told} instead of {possible[0]}")
    report.check(longest > 20, "long texts have more than 20 lines")
    print(f"{others} texts led to another one")


def check_option(report, rom_path):
    game = games.PhantasyStar3.at_field(rom_path)
    console = game.console
    set_script(console, False)
    game.open_menu()
    if games.build_kind(rom_path) == "T":
        console.press("A", 3, 30)                             # the first row of the list: OPTIONS
    for _ in range(2):                                        # SCRIPT and DUNGEON MAP are the last ones
        console.press("UP", 3, 10)
    report.picture(console.screen(), "psiii_improved_option", areas=[(24, 8, 224, 118), (0, 128, 240, 160)])
    console.press("RIGHT", 3, 10)
    report.equal(console.read(SAVE_MEMORY + 0x3FB0, 6), b"GEN\x01\x04\xa1", "the option is kept")
    console.press("RIGHT", 3, 10)
    report.equal(console.read(SAVE_MEMORY + 0x3FB0, 6), b"GEN\x01\x00\xa5", "and changes back")


def run(report, rom_path):
    check_option(report, rom_path)
    check_texts(report, rom_path, names=0, every=1)
    check_texts(report, rom_path, names=1, every=5)
