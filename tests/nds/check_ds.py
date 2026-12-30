"""What only the DS program has: messages, the lower screen, the large picture, saving, the caches, and that every game runs at its speed."""
import os
import random
import tempfile

import numpy as np

import ds_console
import ds_kit
import psc.console
from psc import games
import test_dungeon_map

NIGHT = (8, 10, 32)
SWITCH_LARGE, SWITCH_MAP = (44, 182), (212, 182)
failures, passed = [], 0


def check(right, text):
    global passed
    passed += bool(right)
    if not right:
        failures.append(text)
    print("  %s  %s" % ("pass" if right else "FAIL", text), flush=True)


def lower(console):
    return np.asarray(console.ds.picture(1)).astype(int)


def tap(console, place):
    console.run(5, "", place)
    console.run(30)


def lit_steps(picture, dot, left, top, columns, rows):
    """The squares of the map that are not dark"""
    middle = dot // 2
    return {(x, y) for y in range(rows) for x in range(columns)
            if abs(picture[top + y * dot + middle - 1, left + x * dot + middle - 1] - NIGHT).sum() > 60}


# ---- one check after the other ----

def messages(program, rom):
    """Without a ROM, or with a part of one: a text instead of a game"""
    folder = tempfile.mkdtemp()
    part = os.path.join(folder, "part")
    with open(rom, "rb") as whole, open(part, "wb") as cut:
        cut.write(whole.read(1 << 20))
    for name, place in (("no ROM", "/elsewhere.gba"), ("a part of the ROM", ds_kit.ROM_ON_CARD)):
        card = os.path.join(folder, "card.img")
        ds_console.make_card(card, {place: part})
        ds = ds_console.DS(program, card, log=9)
        ds.run(240)
        text = np.asarray(ds.picture(0)).astype(int)
        check(tuple(text[0, 0] // 8) == tuple(c // 8 for c in NIGHT) and (text.sum(-1) > 600).sum() > 300, f"{name}: a message")


def game(rom, kind, number):
    """To its field and about there: at the right speed, without outdated instructions, with the party on the lower screen"""
    it = kind.at_field(rom) if number else kind(rom)
    if not number:
        it.play_to_instructions()
    console, luck = it.console, random.Random(3)
    console.load()
    before = console.outdated()[0]
    for _ in range(16):
        console.run(24, luck.choice(("UP", "DOWN", "LEFT", "RIGHT", "A", "")))
    name = kind.name if number else "text adventure 1"
    mode = console.half(0x04000000) & 7
    check(mode in (0, 1, 2, 4), f"{name}: display mode {mode}")
    check(console.outdated()[0] == before == 0, f"{name}: no outdated instruction ({console.outdated()[0]})")
    print("        %.0f%% busy, %s" % (100 * (1 - console.load() / (16 * 24)), console.counts()))
    return it


def map_on_lower_screen(rom, kind):
    walker = kind(rom)
    console, name = walker.console, walker.KIND.name
    walker.enter()
    walker.walk(8)
    console.run(40)
    steps = {(x, y) for (_, floor), places in test_dungeon_map.kept(console).items() if floor == walker.where()[0] for x, y in places}
    if walker.NUMBER == 1:
        shown = lit_steps(lower(console), 9, 56, 4, 16, 16)
        check(shown == steps, f"{name}: the lower screen shows {len(shown)} of {len(steps)} steps")
    else:                                                  # where the picture begins is its own affair
        shown = lit_steps(lower(console), 4, 0, 0, 64, 38)
        moves = {(x - sx, y - sy) for x, y in shown for sx, sy in list(steps)[:1]}
        check(any({(x + dx, y + dy) for x, y in steps} == shown for dx, dy in moves), f"{name}: the lower screen shows {len(shown)} of {len(steps)} steps")
    tap(console, (120, 60))
    party = lower(console)
    check((party[176:188, 180:240].sum(-1) > 600).any(), f"{name}: a touch shows the party, with the button MAP")
    tap(console, SWITCH_MAP)
    back = lit_steps(lower(console), *((9, 56, 4, 16, 16) if walker.NUMBER == 1 else (4, 0, 0, 64, 38)))      # its middle is the party now
    check(len(back) == len(shown), f"{name}: MAP brings the map back")
    return walker


def large_picture(console):
    """The two kinds of pictures (LowerScreen9.cpp) are the same: nothing flickers"""
    start = console.read(psc.console.SAVE_MEMORY, 8)
    tap(console, SWITCH_LARGE)
    pictures = []
    for _ in range(12):
        console.run(1)
        pictures.append(np.asarray(console.ds.picture(0)).copy())
    differences = [int((a != b).any(-1).sum()) for a, b in zip(pictures, pictures[1:])]
    check(min(differences) == 0, f"large: pictures in turn are the same ({differences})")
    wide = (pictures[-1].sum(-1) > 0).any(0).sum(), (pictures[-1].sum(-1) > 0).any(1).sum()
    check(wide[0] > 245 and wide[1] > 175, f"large: {wide[0]} x {wide[1]} dots")
    check(console.read(psc.console.SAVE_MEMORY + 6, 1) == b"\1", "large: it is remembered")
    tap(console, SWITCH_LARGE)
    check(console.read(psc.console.SAVE_MEMORY, 3) == b"DMP" and console.read(psc.console.SAVE_MEMORY + 6, 1) == b"\0", f"sharp again (before: {start})")


def saving(rom):
    """A save of the game and the way through a dungeon come to the card, and are there after the next start"""
    it = games.PhantasyStar4(rom, games.PhantasyStar4.example_save())
    console = it.console
    it.play_to_field()
    before = console.save_memory()
    it.set_ram(0xF438, (4321).to_bytes(4, "big"))          # money
    it.set_ram(0xED51, b"\0")                              # otherwise "Game cannot be saved here" in this cellar
    it.open_menu(row=0)                                    # SAVE
    console.press("DOWN", 4, 40)                           # number 2
    console.press("A", 4, 100)
    saved, on_card = console.save_memory(), console.save_on_card()
    check(saved[0x800:] != before[0x800:], "IV has saved")
    check(on_card[0x800:] == saved[0x800:], "the save is on the card")
    console.press("B", 4, 60)
    console.press("B", 4, 60)
    for button in ("RIGHT", "UP", "LEFT", "DOWN", "RIGHT"):
        console.run(50, button)
    console.run(400)
    check(console.save_on_card() == console.save_memory(), "the way through the dungeon is on the card")
    again = games.PhantasyStar4(rom, console.save_on_card())
    again.play_to_field()
    check(again.ram(0xF438, 4) == (4321).to_bytes(4, "big"), "the save goes on after switching off")


def main(program, rom):
    print("saves")
    saving(rom)
    print("messages")
    messages(program, rom)
    print("games")
    for number, kind in enumerate((games.PhantasyStar1, games.PhantasyStar2, games.PhantasyStar3, games.PhantasyStar4, games.Gaiden,
                                   games.PhantasyStarAdventure), 1):
        it = game(rom, kind, number)
        if number in (2, 3):
            found = it.console.symbol("mixer_found")
            check(found & (12 if number == 2 else 3), f"{kind.name}: its mixer is patched ({found:04b})")
        if number == 2:
            large_picture(it.console)
    game(rom, lambda path: games.TextAdventure(path, 1), 0)
    print("maps")
    for kind in (test_dungeon_map.First, test_dungeon_map.Second, test_dungeon_map.Third, test_dungeon_map.Fourth):
        map_on_lower_screen(rom, kind)
    print(f"{passed} passed, {len(failures)} failed")
    return bool(failures)
