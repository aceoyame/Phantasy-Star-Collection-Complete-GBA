"""Phantasy Star II and III: the offer of New Game Plus, yes and no, and what is carried over."""
import os

from psc import games

PORTABLE = True                               # the portable version can do this, too

PEOPLE_3, BAGS_3 = (0xC040, 0x2C0), (0xDE80, 0x140)
BAGGAGE = 0xC627


def finished_save(name, bits):
    with open(os.path.join(games.SAVES, name), "rb") as save_file:
        return games.with_finished_mark(save_file.read(), bits)


def answer_yes(console):
    console.press("DOWN", 4, 14)                          # No stands first
    console.press("A", 4, 30)


def offer(game, save):
    """The save memory of somebody who has finished the game, put in at the first free moment of a new game."""
    game.console.write(games.SAVE_MEMORY, save)
    game.console.run(120)


def check(report, game, save, compare):
    console, name = game.console, game.name
    start = console.state()

    def offer_again():                                    # the portable version has no states while a menu is open
        console.restore(start)
        offer(game, save)

    offer_again()
    report.picture(console.screen(), f"{name}_plus_offer")

    answer_yes(console)
    report.picture(console.screen(), f"{name}_plus_which_save")
    console.press("A", 4, 60)
    report.picture(console.screen(), f"{name}_plus_ready", [(0, 128, 240, 160)])
    console.press("A", 4, 60)
    compare("after yes")
    game.open_menu()
    report.picture(console.screen(), f"{name}_menu_after_plus", [(0, 0, 240, 40)])

    offer_again()
    console.press("A", 4, 30)                             # No
    report.picture(console.screen(), f"{name}_plus_later", [(0, 128, 240, 160)])
    console.press("A", 4, 60)
    compare("after no")
    game.open_menu()                                      # it is still in the menu
    report.picture(console.screen(), f"{name}_menu_with_plus", [(0, 0, 240, 48)])
    console.press("DOWN", 4, 14)
    console.press("A", 4, 60)
    console.press("A", 4, 60)
    console.press("A", 4, 60)
    compare("after no and then the menu")

    offer_again()
    answer_yes(console)
    console.press("B", 4, 30)                             # changed his mind when asked for the save
    console.press("A", 4, 60)
    compare("after yes and back")


def run(report, rom_path):
    game2 = games.PhantasyStar2.at_field(rom_path)
    check(report, game2, finished_save("psii_level_50.sav", game2.finished_bit),
          lambda name: game2.compare(report, "II " + name, 0xC000, 0x800))
    report.equal(game2.ram(0xC00A, 2), b"\x00\x01", "II: level of the hero at the end of the test")

    game3 = games.PhantasyStar3.at_field(rom_path)

    # The levels of III grow by chance, therefore only levels, experience and things are compared.
    def compare3(name):
        report.data(f"III {name}: party and plus", game3.ram(0xC040, 0x40), 0xC040)
        report.data(f"III {name}: bags", game3.ram(*BAGS_3), BAGS_3[0])
        for person in range(5):
            record = 0xC080 + 0x80 * person
            report.data(f"III {name}: person {person}", game3.ram(record + 0x26, 8) + game3.ram(record + 0x3A, 5), record)

    check(report, game3, finished_save("psiii_level_41.sav", game3.finished_bit), compare3)
    generations = game3.console.state()

    # the generations after the first get their levels when they begin
    game3.console.restore(generations)
    game3.console.press("A", 4, 60)
    for generation in range(1, 7):
        game3.console.restore(generations)
        game3.set_ram16(0xD01E, generation)
        game3.console.run(30)
        compare3(f"generation {generation}")
