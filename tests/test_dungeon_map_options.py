"""DUNGEON MAP in the options of I, II, III and IV, with the buttons; and what START, L and R do in IV."""
from psc import games
from psc.console import SAVE_MEMORY
from test_dungeon_map import Fourth

OFF_BITS = SAVE_MEMORY + 5

PORTABLE = True                               # the portable version can do this, too


def to_row_1(game):
    console = game.console
    game.open_menu()
    for _ in range(1 if "original-scripts" in game.rom_path else 2):       # the last row, or the one before Script
        console.press("UP", 4, 14)


def to_row_23(game):
    game.open_menu()
    if games.build_kind(game.rom_path) != "P":  # the menu has more rows than Options
        game.console.press("A", 4, 30)
    game.console.press("UP", 3, 8)


def to_row_4(game):
    game.spend_some_money()
    game.open_menu()
    for _ in range(5):
        game.console.press("DOWN", 4, 14)
    game.console.press("A", 4, 70)
    game.console.press("UP" if game.console.portable else "DOWN", 4, 20)     # one list there, two short ones on the GBA


def check_switch(report, rom_path, kind, go_to_row, number):
    game = kind.at_field(rom_path)
    console, bit = game.console, 1 << (number - 1)
    others = console.read(SAVE_MEMORY + 0x800, 0x7800)
    production = "_production" if games.build_kind(rom_path) == "P" else ""
    go_to_row(game)
    report.check(console.read(SAVE_MEMORY, 3) != b"DMP" or not console.read(OFF_BITS, 1)[0] & bit, f"{kind.name}: on at first")
    report.picture(console.screen(), f"{kind.name}_options_map_on{production}")
    on = console.screen().tobytes()
    console.press("A", 4, 30)
    report.equal(console.read(SAVE_MEMORY, 6), b"DMP\x02\x00" + bytes((bit,)), f"{kind.name}: A turns it off, only here")
    report.picture(console.screen(), f"{kind.name}_options_map_off{production}")
    report.check(console.screen().tobytes() != on, f"{kind.name}: the window says so")
    saved = console.read(SAVE_MEMORY, 0x8000)
    console.press("A", 4, 30)
    report.equal(console.read(OFF_BITS, 1), b"\0", f"{kind.name}: A turns it on again")
    report.equal(console.read(SAVE_MEMORY + 0x800, 0x7800), others, f"{kind.name}: the rest of the save memory")
    again = kind(game.rom_path, saved)                     # it is still off after the console was off
    again.console.run(60)
    report.equal(again.console.read(OFF_BITS, 1), bytes((bit,)), f"{kind.name}: off is kept")


def check_buttons_of_4(report, rom_path):
    walker = Fourth(rom_path)
    game, console = walker.game, walker.console
    game.spend_some_money()
    field = console.state()

    def look(*buttons):
        console.restore(field)
        for button in buttons:
            console.press(button, 5, 70)
        return console.screen().tobytes()

    ground = look()
    pictures = {}
    for off in (0, 8):
        console.restore(field)
        console.write(SAVE_MEMORY, b"DMP\x02\x00" + bytes((off,)))
        pictures[off] = {}
        for button in ("START", "R", "L"):
            console.restore(field)
            console.write(SAVE_MEMORY, b"DMP\x02\x00" + bytes((off,)))
            console.press(button, 5, 70)
            pictures[off][button] = console.screen().tobytes()
            report.picture(console.screen(), f"psiv_{button}_map_{'off' if off else 'on'}")
            console.press("B", 5, 80)
            same = sum(a == b for a, b in zip(ground, console.screen().tobytes())) / len(ground)
            report.check(same > 0.85, f"psiv: B closes {button} ({same:.0%} the same)")

    def differ(a, b):
        return sum(x != y for x, y in zip(a, b)) / len(a)

    for off in (0, 8):
        report.check(differ(pictures[off]["START"], ground) > 0.1, "psiv: START opens the menu with SAVE")
        report.check(differ(pictures[off]["R"], ground) > 0.1, "psiv: R opens the menu of the party")
        report.check(differ(pictures[off]["R"], pictures[off]["START"]) > 0.1, "psiv: START and R are different menus")
    report.check(differ(pictures[0]["L"], ground) > 0.3, "psiv: L opens the map")
    report.check(differ(pictures[8]["START"], pictures[0]["START"]) < 0.1, "psiv: START is the same with the map off")
    report.check(differ(pictures[8]["R"], pictures[0]["R"]) < 0.1, "psiv: R is the same with the map off")


def run(report, rom_path):
    for number, (kind, go_to_row) in enumerate(((games.PhantasyStar1, to_row_1), (games.PhantasyStar2, to_row_23),
                                                (games.PhantasyStar3, to_row_23), (games.PhantasyStar4, to_row_4)), 1):
        check_switch(report, rom_path, kind, go_to_row, number)
    check_buttons_of_4(report, rom_path)
