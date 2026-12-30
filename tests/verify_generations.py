#!/usr/bin/env python3
"""Script: Generations with a pack: every scene, talk, quest and event at its moment in the running game.

    python3 tests/verify_generations.py ROM [--mgba LIBRARY] [--only TEXT] [--pictures FOLDER]

The ROM stands where build.py wrote it, with .psc-script-headers beside it.  For every entry: the words in the ROM are those of the pack; the
entry starts when its conditions are given, by itself, with TALK, or with the game's own text; it has all its pages; the game goes on
afterwards; it is remembered, and what it promises is handed over.  Without a thing that it asks for it does not start, and with Original
nothing of this happens.  test_generations_pack.py is the same as a test of run.py."""
import argparse
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..", "source"), os.path.join(HERE, "..", "source", "ingame"), os.path.join(HERE, "..", "source", "art")]

import gen_script                                          # noqa: E402
import install                                             # noqa: E402
import script_pack                                         # noqa: E402
from psc import console as consoles, games                 # noqa: E402
from psc.console import SAVE_MEMORY                        # noqa: E402

AUTO, HINT, DISABLED, EVENT = 1, 2, 64, 128
PACK = os.path.join(HERE, "..", "source", "ingame", "dialogue", "pack.json")


class Entry:
    def __init__(self, game, number, name, words, text):
        self.game, self.number, self.name, self.text = game, number, name, text
        self.words = words.split()
        self.given = dict(word.partition("=")[::2] for word in self.words)
        self.pages = text.count("\f") + 1

    def list(self, field, base=10):
        return [int(item, base) for item in self.given[field].split(",")] if field in self.given else []

    def names(self, field):
        return [item.replace("_", " ") for item in self.given[field].split(",")] if field in self.given else []


def header_dir(path):
    base = os.path.join(os.path.dirname(path), ".psc-script-headers")
    current = os.path.join(base, "imported")
    return current if os.path.isfile(os.path.join(current, "gen_texts.h")) else base


def entries_of(headers):
    """{game: [Entry]} in the order of the tables in the ROM"""
    routes = {game: [name for name, _, _ in gen_script.read_script(f"generations_ps{game}.txt")] for game in (1, 2)}
    texts, report, _ = script_pack.load(PACK, routes, gen_script.THINGS)
    with open(os.path.join(headers, "gen_texts.h"), encoding="utf-8") as file:
        source = file.read()
    result = {}
    for game in (1, 2):
        part = source.split(f"gen{game}_talks[")[1].split("};")[0]
        result[game] = [Entry(game, int(number), name, report[str(game)]["conditions"].get(name, ""), texts[game, name] or "")
                        for number, name in re.findall(r"/\* (\d+): (.+) \*/", part)]
    return result, source


def words_in_rom(rom, source, entries):
    """Reads every text as gen_page() does it, from one room to the next."""
    room = {name: start for name, (start, _) in install.GENERATIONS_ROOMS.items()}
    first = source.split("gen_pairs[][2] = {")[1].split("};")[0]
    pairs = [tuple(map(int, pair)) for pair in re.findall(r"\{(\d+),(\d+)\}", first)]
    mark = rom.index(b"PSCGEN1\0PSCPACK\0")
    assert mark == room[".gen"] - 0x08000000
    near = bytes(map(int, re.findall(r"\d+", source.split("gen_packed[")[1].split("= {")[1].split("};")[0])))
    packed = rom.index(near, mark)
    count = int(re.search(r"gen_far\[(\d+)\] = \{ \d+ \}", source).group(1)) - 1
    start, end = (address - 0x08000000 for address in install.GENERATIONS_ROOMS[".gen4"])
    far = next(at for at in range(start, end - 4 * count, 4)                         # the list of the texts in other rooms
               if all(rom[at + 4 * i + 3] in (8, 9) for i in range(count + 1)))         # the last one: what people in towns say
    bad = []
    for game in (1, 2):
        part = source.split(f"gen{game}_talks[")[1].split("};")[0]
        places = [int(number) for number in re.findall(r"\{ (\d+), ", part)]
        for entry, place in zip(entries[game], places):
            at = packed + place if place < 0x8000 else int.from_bytes(rom[far + 4 * (place - 0x8000):][:4], "little") - 0x08000000
            data = bytearray()
            while rom[at]:
                if rom[at] == 0x1F:
                    at = 4 * int.from_bytes(rom[at + 1:at + 4], "little")
                    continue
                data.append(rom[at])
                at += 1
            if gen_script.unpack(pairs, bytes(data)) != entry.text:
                bad.append(entry.name)
    return bad


class First:
    """Phantasy Star I"""
    RAM = 0x02015ADC - 0xC000
    LETTER, GREAT = 0x37, (0x3C, 0x30, 0x0F, 0x18)

    def __init__(self, rom):
        self.game = games.PhantasyStar1.at_field(rom)
        self.console = self.game.console
        self.start = self.console.state()

    def script(self, on):
        self.console.write(SAVE_MEMORY + 0x3FB0, bytes((*b"GEN\x01", on, on ^ 0xA5)))

    def put(self, address, *values):
        self.console.write(self.RAM + address, bytes(values))

    def moment(self, entry, entries, on=1):
        self.console.restore(self.start)
        self.script(on)
        stage = int(entry.given.get("stage", "0").split("-")[0])
        people = {0} | {1 + "MTL".index(who) for who in entry.given.get("with", "").split(",") if who}
        people |= {who for who, joined in ((1, 1), (2, 2), (3, 4)) if stage >= joined}
        things = entry.list("has", 16)
        if "stage" not in entry.given:
            stage = 6 if 3 in people else 2 if 2 in people else 1 if 1 in people else 0
        lacks = entry.list("lacks", 16)
        for who in range(4):
            self.put(0xC400 + 16 * who, int(who in people))
            self.put(0xC405 + 16 * who, int(who in people))
            self.put(0xC40A + 16 * who, 2, 0x10, 0)
        self.put(0xC4F0, max(people))
        self.put(0xC500, *[0] * 0x19)
        self.put(0xC516, int(stage >= 13))
        self.put(0xC504, 7 if stage >= 6 else 1 if stage == 5 else 0)
        if stage == 3 and self.LETTER not in things:
            things.append(self.LETTER)
        for flag in entry.list("flag", 16):
            self.put(0xC500 + flag, 0xFF)
        if "hint" in entry.words:                         # the hints before this one ask for things that are missing: they are there
            for other in entries:
                if other.name == entry.name:
                    break
                if "hint" in other.words and "town" not in other.given:
                    things += [thing for thing in other.list("lacks", 16) if thing not in things + lacks]
        assert not set(things) & set(lacks)
        self.put(0xC4C0, *things, *[0] * (24 - len(things)))
        self.put(0xC4E2, len(things))
        world = int(entry.given["town"], 16) if "town" in entry.given else int(entry.given.get("world", 0))
        self.put(0xC309, world)
        seen = bytearray(b"\xff" * 7)
        numbers = {other.name: other.number for other in entries}
        for name in [*entry.names("before"), *([] if "hint" in entry.words else [entry.name])]:
            seen[numbers[name] >> 3] &= ~(1 << (numbers[name] & 7)) & 255
        self.put(0xC3E0, 0xA7, *seen)
        self.meseta = int.from_bytes(self.game.ram(0xC4E0, 2), "little")

    def begin(self, entry):
        self.console.run(250) if "auto" in entry.words else self.console.press("L", 6, 250)
        return self.game.ram(0xDEAD)[0] == entry.number + 1

    def quiet(self, entry):
        self.console.press("L", 6, 200)
        return self.game.ram(0xDEAD) == b"\0"

    def without(self, entry, entries):
        """Does it stay quiet if one of its things is missing?"""
        for thing in entry.list("has", 16):
            self.moment(entry, entries)
            things = [other for other in self.game.ram(0xC4C0, self.game.ram(0xC4E2)[0]) if other != thing]
            self.put(0xC4C0, *things, *[0] * (24 - len(things)))
            self.put(0xC4E2, len(things))
            if self.begin(entry):
                return False
        return True

    def watch(self, entry, picture):
        pages = 0
        while self.game.ram(0xDEAD) != b"\0" and pages < 90:
            picture(pages, self.console.screen())
            pages += 1
            self.console.press("A", 6, 30)
        self.console.run(200)
        return pages

    def is_over(self, entry):
        return self.game.ram(0xC202) == b"\x09" and self.game.ram(0xC3C3) == b"\0"

    def is_remembered(self, entry):
        return self.game.ram(0xC3E1 + (entry.number >> 3))[0] >> (entry.number & 7) & 1

    def has_paid(self, entry):
        paid = int.from_bytes(self.game.ram(0xC4E0, 2), "little") - self.meseta
        return paid == int(entry.given.get("pays", 0))


class Second:
    """Phantasy Star II"""
    # story flags of each part, as gen2_stage() reads them
    FLAGS = {0: (), 1: (0x05,), 2: (0x05, 0x15), 3: (0x05, 0x15, 0x22), 4: (0x05, 0x15, 0x22, 0x16)}
    FLAGS[5] = (*FLAGS[4], 0x37)
    FLAGS[6] = (*FLAGS[5], 0x36)
    FLAGS[7] = (*FLAGS[6], 0x2D, 0x2F, 0x31, 0x33)
    FLAGS[8] = (*FLAGS[7], 0x3E, 0x3F)
    FLAGS[9] = (*FLAGS[8], 0x0A)
    FLAGS[10] = (*FLAGS[9], 0x43)
    FLAGS[11] = (*FLAGS[10], 0x44)
    ALL = FLAGS[11]
    # the part of the story in which a text of the game appears
    TEXTS = {0x11: 2, 0x09: 1, 0x18: 4}

    def __init__(self, rom):
        self.game = games.PhantasyStar2.at_field(rom)
        self.console = self.game.console
        self.start = self.console.state()
        with open(os.path.join(HERE, "..", "source", "ingame", "ps2_places.h"), encoding="utf-8") as header:
            rows = re.findall(r'"[^"]+", (0x\w+), (0x\w+), (0x\w+)', header.read())
        self.arrivals = {int(number, 16): (int(y, 16), int(x, 16)) for number, y, x in rows}

    def script(self, on):
        bits = 2 * on
        self.console.write(SAVE_MEMORY + 0x3FB0, bytes((*b"GEN\x01", bits, bits ^ 0xA5)))

    def bit(self, number):
        return (0xC7F1 + (number >> 3) if number < 56 else 0xC7FD + ((number - 56) >> 3)), 1 << (number & 7)

    def moment(self, entry, entries, on=1):
        self.console.restore(self.start)
        self.script(on)
        stage = int(entry.given.get("stage", "4" if "place" in entry.given else "0").split("-")[0])
        party = [0, *entry.list("with")]
        if "text" in entry.given:
            stage = self.TEXTS[int(entry.given["text"], 16) >> 8]
        if stage < 5 and 1 not in party and "gone" not in entry.words:
            party.insert(1, 1)
        for flag in self.ALL:
            self.game.set_ram(0xC700 + flag, (flag in self.FLAGS[stage],))
        self.game.set_ram(0xC7E0, bytes((0, 0, 0xFF, 0xFF, 7, 0, 3, 1, 4, 0, 0, 0, 0, 0, 0, 0)))     # all talks with Nei are held
        if "event" in entry.words and "gone" not in entry.words and any(
                "gone" in other.words and other.given.get("text") == entry.given["text"] for other in entries):
            self.game.set_ram(0xC7E5, (2,))               # Nei is in the Clone Labs: the scene for this
        self.game.set_ram16(0xC600, len(party) - 1)
        for place, who in enumerate(party):
            self.game.set_ram16(0xC608 + 2 * place, who)
            self.game.set_ram16(0xC002 + 64 * who, 50)
            self.game.set_ram(0xC027 + 64 * who, bytes(17))
        things = entry.list("need")
        self.game.set_ram(0xC027, bytes((len(things), *things)))
        place = int(entry.given.get("place", "4").split("-")[0], 16)
        seen = bytearray(b"\xff" * 16)
        self.game.set_ram(0xC7F0, b"\xA7" + b"\xff" * 7 + bytes(5) + b"\xff" * 3)
        y, x = self.arrivals[place]
        for address, value in ((0xC640, place), (0xC642, y), (0xC644, x), (0xF734, 0xFFFF)):
            self.game.set_ram16(address, value)
        self.console.run(200)
        numbers = {other.name: other.number for other in entries}
        for name in [*entry.names("before"), *([] if {"hint", "event"} & set(entry.words) else [entry.name])]:
            at, bit = self.bit(numbers[name])
            self.game.set_ram(at, bytes((self.game.ram(at)[0] & ~bit & 255,)))
        self.meseta = int.from_bytes(self.game.ram(0xC620, 4), "big")
        self.things = self.game.ram(0xC027, 17)

    def scene(self):
        if self.console.portable:                         # a black frame around the scene
            screen = self.console.screen()
            return screen.crop((0, 0, 320, 32)).getbbox() is None and screen.crop((0, 200, 320, 224)).getbbox() is None
        return self.console.half(0x04000000) & 0x0F00 == 0x0100

    def begin(self, entry):
        if "event" in entry.words:
            self.game.set_ram16(0xDE10, 0x1C)
            self.game.set_ram16(0xCD00, int(entry.given["text"], 16))
            self.console.run(120)
        elif "auto" in entry.words:
            self.console.run(150)
        else:
            self.game.open_talk()
            if not self.scene():                          # first a message about Nei's points
                self.console.press("A", 3, 90)
        return self.scene()

    def quiet(self, entry):
        if "event" in entry.words:
            self.game.set_ram16(0xDE10, 0x1C)
            self.game.set_ram16(0xCD00, int(entry.given["text"], 16))
        self.console.run(200)
        return not self.scene()

    def without(self, entry, entries):
        """Does it stay quiet if one of its things is missing?"""
        for thing in entry.list("need"):
            self.moment(entry, entries)
            things = [other for other in entry.list("need") if other != thing]
            self.game.set_ram(0xC027, bytes((len(things), *things, 0)))
            self.begin(entry)
            if self.scene() and "auto" in entry.words:
                return False
            self.watch(entry, lambda page, screen: None)
            if "hint" not in entry.words and self.is_remembered(entry):
                return False
        return True

    def watch(self, entry, picture):
        pages = 0
        while self.scene() and pages < 200:
            self.console.run(240)
            picture(pages, self.console.screen())
            pages += 1
            self.console.press("A", 3, 60)
        return pages

    def is_over(self, entry):
        if "event" not in entry.words:
            self.console.run(60)
            return self.game.can_walk()
        self.console.run(60)
        self.tail = " ".join(self.game.text().replace("|", " ").split())
        return bool(self.tail)

    def is_remembered(self, entry):
        at, bit = self.bit(entry.number)
        return self.game.ram(at)[0] & bit

    def has_paid(self, entry):
        things = self.game.ram(0xC027, 17)
        wanted = [*self.things[1:1 + self.things[0]], *entry.list("gives")]
        return (int.from_bytes(self.game.ram(0xC620, 4), "big") - self.meseta == int(entry.given.get("pays", 0)) and
                list(things[1:1 + things[0]]) == wanted)


def check(rom_path, only="", pictures=None):
    """Yields (game, name, pages, problems, the game's own text after an event); the words in the ROM come first."""
    with open(rom_path, "rb") as file:
        rom = file.read()
    entries, source = entries_of(header_dir(rom_path))
    yield 0, "the words in the ROM", 0, words_in_rom(rom, source, entries), ""
    for number, player in ((1, First), (2, Second)):
        play = player(rom_path)
        for entry in entries[number]:
            if not entry.text or not entry.name.startswith(only):
                continue
            problems = []

            def picture(page, screen, entry=entry):
                if pictures:
                    os.makedirs(pictures, exist_ok=True)
                    screen.save(os.path.join(pictures, f"{number}_{entry.number:03}_{entry.name.replace(' ', '_')}_{page:02}.png"))

            play.moment(entry, entries[number])
            if not play.begin(entry):
                problems.append("does not begin")
            else:
                pages = play.watch(entry, picture)
                if pages != entry.pages:
                    problems.append(f"{pages} pages instead of {entry.pages}")
                if not play.is_over(entry):
                    problems.append("the game does not go on")
                if not {"hint", "event"} & set(entry.words):
                    problems += [] if play.is_remembered(entry) else ["not remembered"]
                    problems += [] if play.has_paid(entry) else ["wrong things or Meseta"]
            tail = play.tail if "event" in entry.words and not problems else ""
            if not play.without(entry, entries[number]):
                problems.append("starts without its thing")
            play.moment(entry, entries[number], on=0)
            if not play.quiet(entry):
                problems.append("speaks with Original")
            yield number, entry.name, entry.pages, problems, tail


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("rom")
    parser.add_argument("--mgba", metavar="LIBRARY")
    parser.add_argument("--only", default="")
    parser.add_argument("--pictures")
    args = parser.parse_args()
    if args.mgba:
        consoles.use_mgba(args.mgba)
    done = failed = 0
    for number, name, pages, problems, tail in check(os.path.abspath(args.rom), args.only, args.pictures):
        done += 1
        failed += bool(problems)
        tail = f'  then: "{tail}"' if tail else ""
        print(f"  {'FAIL' if problems else 'pass'}  {number} {name:22} {pages:3} pages  {'; '.join(problems)}{tail}", flush=True)
    print(f"{done} checked, " + ("all pass" if not failed else f"{failed} FAILED"))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
