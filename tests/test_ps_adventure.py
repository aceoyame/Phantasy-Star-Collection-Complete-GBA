"""Phantasy Star Adventure (Game Gear): the beginning of the story, with every command once."""
from psc import games

PORTABLE = True                               # the portable version can do this, too
# what is pressed; there is a picture after each line
WAY = ("", "A A A A A A A A", "DOWN A", "A DOWN A", "A A A B DOWN A", "A A A A A A", "B B DOWN A", "A A B B UP A",
       "A A B B UP UP UP A", "RIGHT A", "A A A A")


def run(report, rom_path):
    game = games.PhantasyStarAdventure.at_field(rom_path)
    console = game.console
    for number, buttons in enumerate(WAY):
        for button in buttons.split():
            console.press(button, 6, 90)
        console.run(300)                                   # the texts come letter by letter
        report.picture_soon(console, f"psa_{number:02d}")
