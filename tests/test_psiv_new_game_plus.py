"""Phantasy Star IV: the offer of New Game Plus, yes and no, and the way through the DEBUG list."""
from psc import games

PORTABLE = True                               # the portable version can do this, too

SLOT_START, SLOT_SIZE = 0x2100, 0xA00        # saved games inside the save memory
SUMS = 0x2014                                # their check sums, two bytes each
PEOPLE = 11


def save_with_two_games():
    """The level 1 game that is played, and a level 60 game in the second place."""
    save = bytearray(games.PhantasyStar4.example_save())
    with open(games.SAVES + "/psiv_level_60.sav", "rb") as save_file:
        strong = save_file.read()
    save[SLOT_START + SLOT_SIZE:SLOT_START + 2 * SLOT_SIZE] = strong[SLOT_START:SLOT_START + SLOT_SIZE]
    save[SUMS + 2:SUMS + 4] = strong[SUMS:SUMS + 2]
    return games.with_finished_mark(save, games.PhantasyStar4.finished_bit)


def levels(game):
    return [game.ram(0xF500 + 0x80 * person + 9)[0] for person in range(PEOPLE)]


def meseta(game):
    return int.from_bytes(game.ram(0xF438, 4), "big")


def play_to_offer(rom_path):
    game = games.PhantasyStar4(rom_path, save_with_two_games())
    game.play_to_field()
    game.console.run(120)
    return game


def comes_back(console, picture):
    """Something moves on this map, therefore one of the next pictures has to be the same."""
    for _ in range(400):
        if console.screen() == picture:
            return True
        console.run(1)
    return False


def run(report, rom_path):
    game = play_to_offer(rom_path)
    console = game.console
    question = (game.list_window(2), game.HELP_WINDOW)
    message = (game.HELP_WINDOW,)
    debug_list = (game.list_window(6), game.HELP_WINDOW)

    report.picture(console.screen(), "psiv_plus_offer", question)
    report.equal(levels(game)[0], 1, "Chaz's level before")

    # yes: the second save
    console.press("A", 4, 60)
    report.picture(console.screen(), "psiv_plus_which_save", question)
    console.press("DOWN", 4, 20)
    console.press("A", 4, 60)
    report.picture(console.screen(), "psiv_plus_ready", message)
    report.equal(levels(game), [60, 7, 1, 60, 6, 60, 60, 20, 25, 60, 35], "levels after yes")
    report.equal(meseta(game), 765432, "Meseta after yes")
    report.data("everything that is saved, after yes", game.ram(0xF100, 0xA00), 0xF100)
    console.press("A", 4, 300)
    field = console.screen()

    # no: nothing changes, and the offer does not come back by itself
    game = play_to_offer(rom_path)
    console = game.console
    console.press("DOWN", 4, 20)
    console.press("A", 4, 60)
    report.picture(console.screen(), "psiv_plus_later", message)
    console.press("A", 4, 60)
    report.check(comes_back(console, field), "after no the field is not back on the screen")
    report.equal(levels(game)[0], 1, "Chaz's level after no")
    report.data("everything that is saved, after no", game.ram(0xF100, 0xA00), 0xF100)

    # but it is still in the DEBUG list, as the last row
    game.open_menu(row=4)
    console.press("UP", 4, 20)
    report.picture(console.screen(), "psiv_debug_last_row", debug_list)
    console.press("A", 4, 60)
    console.press("DOWN", 4, 20)
    console.press("A", 4, 60)
    report.equal(levels(game)[0], 60, "Chaz's level after choosing it in the DEBUG list")
    console.press("A", 4, 120)

    # with a stronger party there is nothing to offer any more
    game.open_menu(row=4)
    console.press("UP", 4, 20)
    report.picture(console.screen(), "psiv_debug_last_row_after_plus", debug_list)
