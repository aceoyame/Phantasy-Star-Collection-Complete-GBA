"""Phantasy Star IV: shops and inns show the keeper's face, shops also the greeting and what a thing is (GBA version)."""
from psc import games

FACE = (30, 31, 78, 79)
CHOICE = (30, 80, 78, 108)                    # BUY and SELL
WORDS = (18, 114, 222, 148)                   # the window at the lower edge
ITEM_SHOP, INN = 11, 9                        # rows of the first town in ps4_places.h


def run(report, rom_path):
    game = games.PhantasyStar4.at_field(rom_path)
    if games.build_kind(rom_path) == "P":
        game.spend_some_money()  # A cleared untouched save would open the NG+ prompt.
        game.set_finished(True)  # Exercise the unlocked route on a cleared player save.
    console = game.console
    field = console.state()

    def go_to(row):
        """Travels to a room of the first town with DEBUG > TRAVEL > WARP > MOTAVIA TOWNS > PIATA, and walks from the door to the middle."""
        console.restore(field)
        game.warp(1, 0, row)
        console.run(240)
        console.press("UP", 32, 20)
        console.press("LEFT", 8 if row == ITEM_SHOP else 72, 20)

    def see(name, *areas):
        report.picture(console.screen(), name, areas)

    go_to(ITEM_SHOP)
    for button, frames in (("UP", 30), ("RIGHT", 8), ("UP", 8)):
        console.press(button, frames, 20)
    console.press("A", 4, 90)
    see("psiv_shop_greeting", FACE, CHOICE, WORDS)
    console.press("A", 4, 90)
    see("psiv_shop_goods", FACE, WORDS)       # what the first thing is
    console.press("B", 4, 90)
    see("psiv_shop_again", FACE, CHOICE, WORDS)
    console.press("DOWN", 4, 30)
    console.press("A", 4, 90)
    see("psiv_shop_sell", FACE, WORDS)

    go_to(INN)
    console.press("RIGHT", 70, 20)
    console.press("UP", 40, 20)
    console.press("A", 4, 150)
    see("psiv_inn_welcome", FACE, WORDS)
    console.press("A", 4, 150)
    see("psiv_inn_price", FACE, WORDS)
