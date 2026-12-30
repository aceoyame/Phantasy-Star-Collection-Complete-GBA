"""One save file for both versions: a save of the GBA version goes on in the portable version, and the other way round.

II, III and IV run differently there, so their saves are carried over (portable/collection/cartridge_saves.c).  This test needs
both versions: it runs with --portable, and starts the GBA version itself.
"""
import os

from psc.console import gba_version
from psc.games import SAVES, PhantasyStar2, PhantasyStar3, PhantasyStar4

ONLY_PORTABLE = True
GBA_SAVE_SIZE = 0x8000


def example(name):
    with open(os.path.join(SAVES, name), "rb") as save_file:
        return save_file.read()


def compare(report, portable, on_gba, party, message):
    """The same people, things and money in both?"""
    ours, theirs = party(portable), party(on_gba)
    different = [at for at, (one, other) in enumerate(zip(ours, theirs)) if one != other]
    report.check(not different, f"{message}: {len(different)} bytes differ, the first is number {different[:1]}")


def in_both(play, *arguments):
    """The same with the GBA version and with the portable version."""
    with gba_version():
        on_gba = play(*arguments)
    return on_gba, play(*arguments)


# ---- Phantasy Star II ----

NEW_CONTINUE_ERASE, LIST_OF_SAVES, LETTERS = 0x37, 0x25, 0x24                      # windows, in the variable DE54


def continue_2(rom_path, save, number):
    """Continues save number (from 1).  The portable version has four, the GBA version two."""
    game = PhantasyStar2(rom_path, save)
    console = game.console
    game.choose_in_launcher(1)
    console.run(560)
    console.press("START", 6, 100)
    for _ in range(20):                                  # it tells which saves are right
        if game.ram16(0xDE54) == NEW_CONTINUE_ERASE:
            break
        console.press("B", 6, 100)                       # B goes on too, but chooses nothing
    console.run(60)
    for button, wait in (("DOWN", 100), ("A", 250), *[("DOWN", 30)] * (number - 1)):
        console.press(button, 6, wait)
    for _ in range(40):
        console.press("A", 6, 160)
        if game.can_walk():
            break
    game.quiet_nei()                                     # she is alive in this save and would begin to chat on the way
    console.run(60)
    return game


def party_2(game):
    """People, flags of the story, money and place."""
    return game.ram(0xC000, 0x200) + game.ram(0xC700, 0x100) + game.ram(0xC600, 0x90)


def save_2(game, number):
    """From the place of the example into the house beside it, and there saves under this number with the name A."""
    console = game.console
    console.press("RIGHT", 236, 20)
    console.press("UP", 30, 150)
    for window in (LIST_OF_SAVES, LETTERS):
        for _ in range(40):
            console.press("A", 6, 130)
            if game.ram16(0xDE54) == window:
                break
        if window == LIST_OF_SAVES:
            for _ in range(number - 1):
                console.press("DOWN", 6, 30)
    for button in ("A", "DOWN", "DOWN", "DOWN", "RIGHT", "RIGHT", "A"):                # A, then the word END
        console.press(button, 4, 60)
    console.run(120)


def test_2(report, rom_path):
    save = example("psii_level_50.sav")
    on_gba, portable = in_both(continue_2, rom_path, save, 1)
    report.equal(portable.ram(0xC600, 2), b"\x00\x03", "II: a party of four in the portable version")
    compare(report, portable, on_gba, party_2, "II: a save of the GBA version")
    portable.set_options(names=1)                        # windows with Rudger, Anne and Huey, but the save has the English letters
    save_2(portable, 2)
    portable.set_options()
    shared = portable.console.save_memory()
    report.check(shared[0x800:0xC00] == save[0x800:0xC00], "II: saving under 2 has changed the first save")
    on_gba, portable = in_both(continue_2, rom_path, shared[:GBA_SAVE_SIZE], 2)
    for game in (on_gba, portable):                      # the GBA version exchanges the names when a window opens
        game.console.press("B", 4, 60)
        game.console.press("B", 4, 60)
    report.equal(on_gba.ram(0xC600, 2), b"\x00\x03", "II: a party of four, saved by the portable version, on the GBA")
    compare(report, portable, on_gba, party_2, "II: a save of the portable version")


# ---- Phantasy Star III ----

INN = (198, 312, 320, (0, 1))                             # map, place, view: the inn of Landen


def continue_3(rom_path, save):
    """Continues the first save."""
    game = PhantasyStar3(rom_path, save)
    console = game.console
    game.choose_in_launcher(2)
    console.run(1000)
    for button in ("START",) * 3 + ("A",) * 20:
        console.press(button, 6, 120)
        if game.ram16(0xD022) and game.ram(0xC080)[0] & 0x80:
            break
    console.run(200)
    return game


def party_3(game):
    """People, bags, techniques, money, flags of the story, generation and map; without places on the screen and addresses."""
    people = b"".join(game.ram(0xC080 + 0x80 * place + 0x24, 0x30) for place in range(5))
    return people + game.ram(0xDE80, 0x140) + game.ram(0xC040, 4) + game.ram(0xBF00, 0x100) + game.ram(0xD01E, 2) + game.ram(0xD022, 2)


def save_3(game):
    """Goes to the inn, rests and saves in position 1."""
    console = game.console
    game.set_ram(0xC040, (500).to_bytes(4, "big"))
    game.go_to(*INN)
    console.press("UP", 20, 10)
    for _ in range(6):
        console.press("A", 6, 130)
    console.run(60)


def test_3(report, rom_path):
    save = example("psiii_level_41.sav")
    on_gba, portable = in_both(continue_3, rom_path, save)
    report.equal(portable.ram(0xC0AD), b"\x29", "III: level of Rhys in the portable version")
    compare(report, portable, on_gba, party_3, "III: a save of the GBA version")

    portable = PhantasyStar3.at_field(rom_path)
    save_3(portable)
    shared = portable.console.save_memory()[:GBA_SAVE_SIZE]
    on_gba, portable = in_both(continue_3, rom_path, shared)
    report.equal(on_gba.ram(0xC040, 4), (495).to_bytes(4, "big"), "III: money, saved by the portable version, on the GBA")
    compare(report, portable, on_gba, party_3, "III: a save of the portable version")
    on_gba.console.press("A", 6, 120)
    portable.console.press("A", 6, 120)
    report.equal(on_gba.ram(0xD284, 2), portable.ram(0xD284, 2), "III: talking to the innkeeper after that")


# ---- Phantasy Star IV ----


def continue_4(rom_path, save):
    """Continues the save that was written last."""
    game = PhantasyStar4(rom_path, save)
    game.play_to_field()
    return game


def party_4(game):
    return game.ram(0xF100, 0xA00)


def test_4(report, rom_path):
    save = example("psiv_level_60.sav")
    on_gba, portable = in_both(continue_4, rom_path, save)
    report.equal(portable.ram(0xF508, 2), b"\x00\x3C", "IV: level of Chaz in the portable version")
    compare(report, portable, on_gba, party_4, "IV: a save of the GBA version")

    portable.set_ram(0xF438, (4321).to_bytes(4, "big"))
    portable.set_ram(0xED51, b"\0")                      # otherwise "Game cannot be saved here" in this cellar
    portable.open_menu(0)
    portable.console.press("DOWN", 4, 40)                # number 2
    portable.console.press("A", 4, 100)
    shared = portable.console.save_memory()[:GBA_SAVE_SIZE]
    report.check(shared[0x2100:0x2B00] == save[0x2100:0x2B00], "IV: saving under 2 has changed the first save")
    on_gba, portable = in_both(continue_4, rom_path, shared)
    report.equal(on_gba.ram(0xF438, 4), (4321).to_bytes(4, "big"), "IV: money, saved by the portable version, on the GBA")
    compare(report, portable, on_gba, party_4, "IV: a save of the portable version")


def run(report, rom_path):
    test_2(report, rom_path)
    test_3(report, rom_path)
    test_4(report, rom_path)
