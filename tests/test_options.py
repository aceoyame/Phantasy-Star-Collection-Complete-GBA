"""Phantasy Star II and III: every value of every option, chosen with the buttons, and the record in the save memory."""
from psc import games

PORTABLE = True                               # the portable version can do this, too

ORDER = ("EASY", "NORMAL", "HARD", "EXPERT")


def check_window(report, game, option_count, record_start, record_length):
    console = game.console
    start = console.state()
    save_start = games.SAVE_MEMORY + record_start

    direct = games.build_kind(game.rom_path) == "P"

    def open_options():
        game.open_menu()
        if not direct:  # With only one available item START opens Options directly.
            console.press("A", 4, 30)

    open_options()
    for row in range(option_count):
        report.picture(console.screen(), f"{game.name}_options_{row + 1}")
        console.press("DOWN", 3, 8)

    # five steps to the right and five to the left pass every value and come back to the first
    for row in range(option_count):
        console.restore(start)
        open_options()
        for _ in range(row):
            console.press("DOWN", 3, 8)
        for step, button in enumerate(("RIGHT",) * 5 + ("LEFT",) * 5 + ("A",) * 2):
            console.press(button, 3, 8)
            report.data(f"{game.name} option {row + 1} step {step + 1} {button}", console.read(save_start, record_length),
                        record_start)
        report.picture(console.screen(), f"{game.name}_options_{row + 1}_changed")
        console.press("B", 4, 60)
        game.compare(report, f"{game.name} option {row + 1}: the game's memory", *game.PEOPLE_AREA)

    # a damaged record counts as the original settings
    console.restore(start)
    console.write(save_start, bytes(range(1, record_length + 1)))
    open_options()
    report.picture(console.screen(), f"{game.name}_options_after_damage")
    console.press("RIGHT", 3, 8)
    report.data(f"{game.name} record after damage", console.read(save_start, record_length), record_start)


def run(report, rom_path):
    check_window(report, games.PhantasyStar2.at_field(rom_path), 6, 0x3FC0, 12)
    check_window(report, games.PhantasyStar3.at_field(rom_path), 9, 0x3FD0, 15)
