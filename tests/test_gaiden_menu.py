"""Phantasy Star Gaiden: the lists behind START (debug, New Game Plus), and what they change in the memory of the game."""
from psc import games

PORTABLE = True                               # the portable version can do this, too
SAVED = (0xC4F8, 0xE5)                        # what the game saves, without the sum in front of it
OUR_RECORD, OUR_COPIES = 0x0E006F00, 0x0E006E00
LEVEL, MESETA, RESTORE, ITEM, FINISHED = range(5)


def run(report, rom_path):
    check_tools(report, rom_path)
    check_new_game_plus(report, rom_path)


def check_tools(report, rom_path):
    game = games.Gaiden.at_field(rom_path)
    console = game.console
    game.set_finished(True)
    field = console.state()

    def open_tools(row):
        console.restore(field)
        game.open_menu()
        console.press("DOWN", 5, 30)
        console.press("A", 5, 50)
        for _ in range(row):
            console.press("DOWN", 5, 25)

    def compare(name):
        report.data(name, game.ram(*SAVED), SAVED[0])

    open_tools(LEVEL)
    report.picture(console.screen(), "gaiden_tools")
    for presses in (1, 8, 20):
        for _ in range(presses):
            console.press("RIGHT", 5, 25)
        console.press("A", 5, 30)
        compare(f"level, {presses} to the right")
    report.picture(console.screen(), "gaiden_tools_level")
    open_tools(MESETA)
    for number, button in enumerate(("RIGHT",) * 8 + ("LEFT",) * 3):
        console.press(button, 5, 25)
        report.data(f"meseta {number}", game.ram(0xC58B, 2), 0xC58B)
    open_tools(RESTORE)
    console.write(0x02015ADC + 0x52F, b"\x01")            # an ailment, 1 HP
    console.write(0x02015ADC + 0x533, b"\x01")
    console.press("A", 5, 30)
    compare("restored")
    report.picture(console.screen(), "gaiden_tools_restored")
    open_tools(ITEM)
    for number in range(75):                              # every thing of the game, and around the end
        if number % 9 == 0:
            report.picture(console.screen(), f"gaiden_tools_item_{number + 1:02}")
        console.press("A", 5, 25)
        console.press("RIGHT", 5, 25)
    compare("one of everything")
    console.press("LEFT", 5, 25)
    console.press("LEFT", 5, 25)
    report.picture(console.screen(), "gaiden_tools_item_back")

    game.set_finished(False)
    console.press("DOWN", 5, 25)
    report.picture(console.screen(), "gaiden_tools_finish")
    console.press("A", 5, 30)
    report.data("finished mark", console.read(games.SAVE_MEMORY + games.FINISHED_MARK, 6))


def check_new_game_plus(report, rom_path):
    save = games.Gaiden.strong_save(rom_path, 0)
    save = games.Gaiden.strong_save(rom_path, 1, heroes=(1, 2, 3), levels=(12, 11, 10), save=save)
    game = games.Gaiden(rom_path, games.with_finished_mark(save, 16))
    console = game.console
    game.play_to_first_heroes()
    report.picture(console.screen(), "gaiden_plus_offer")
    offer = console.state()

    def compare(name):
        report.data(name, game.ram(*SAVED), SAVED[0])
        report.data(name + ", our record", console.read(OUR_RECORD, 49), OUR_RECORD)

    for slot in range(2):
        console.restore(offer)
        console.write(games.SAVE_MEMORY, games.with_finished_mark(save, 16))
        console.run(2)
        for _ in range(slot + 1):
            console.press("DOWN", 5, 40)
        report.picture(console.screen(), f"gaiden_plus_save_{slot + 1}")
        console.press("A", 5, 160)
        compare(f"after yes, save {slot + 1}")
        report.picture(console.screen(), f"gaiden_field_after_plus_{slot + 1}", [game.HOUSE])

    console.restore(offer)
    console.write(games.SAVE_MEMORY, games.with_finished_mark(save, 16))
    console.write(OUR_RECORD, b"\xff" * 49)
    console.run(2)
    console.press("A", 5, 160)
    compare("after no")
    game.open_menu()
    report.picture(console.screen(), "gaiden_menu_with_plus", [game.MENU_WINDOW])
