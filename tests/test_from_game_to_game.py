"""From Phantasy Star II back to the launcher, and from there into Phantasy Star I: nothing of the first game may be left."""
from psc import games


def run(report, rom_path):
    game = games.PhantasyStar2.at_field(rom_path)
    console = game.console
    console.press("SELECT", 6, 60)                         # CONTINUE, QUIT
    console.press("DOWN", 5, 30)
    console.press("A", 6, 500)
    report.picture(console.screen(), "launcher_after_quit")
    console.press("START", 10, 200)
    console.press("A", 6, 560)                             # the first game
    console.press("START", 8, 150)
    report.picture_soon(console, "psi_title_after_psii")
    console.press("A", 6, 150)
    for _ in range(35):                                    # the prologue
        console.press("A", 5, 60)
    console.run(200)
    report.picture(console.screen(), "psi_field_after_psii", [(0, 0, 100, 160)])
