"""Phantasy Star I: the lists behind Options (debug, New Game Plus), and what they change in the memory of the game."""
from psc import games

PORTABLE = True                               # the portable version can do this, too
SAVED = (0xC300, 0x400)                       # what the game saves
LEVEL, PARTY, MESETA, RESTORE, ITEM, GO, FIGHT, FINISHED = range(8)


def run(report, rom_path):
    check_tools(report, rom_path)
    check_new_game_plus(report, rom_path)


def check_tools(report, rom_path):
    game = games.PhantasyStar1.at_field(rom_path)
    console = game.console
    game.set_finished(True)
    field = console.state()

    def step(button):
        """This menu needs up to 16 frames until it looks at the buttons again."""
        console.press(button, 6, 18)

    def open_tools(row):
        console.restore(field)
        game.open_menu()
        step("DOWN")
        console.press("A", 4, 30)
        for _ in range(row):
            step("DOWN")

    def compare(name):
        report.data(name, game.ram(*SAVED), SAVED[0])

    open_tools(LEVEL)
    report.picture(console.screen(), "psi_tools")
    for presses in (1, 8, 20):
        for _ in range(presses):
            step("RIGHT")
        console.press("A", 4, 20)
        compare(f"level, {presses} to the right")
    report.picture(console.screen(), "psi_tools_level")
    for people in range(1, 5):
        open_tools(PARTY)
        for _ in range(people - 1):
            step("RIGHT")
        console.press("A", 4, 20)
        compare(f"party of {people}")
    report.picture(console.screen(), "psi_tools_party")
    step("LEFT")
    step("LEFT")
    console.press("A", 4, 20)
    compare("party of 4, then of 2")

    open_tools(MESETA)
    for number, button in enumerate(("RIGHT",) * 8 + ("LEFT",) * 3):
        step(button)
        report.data(f"meseta {number}", game.ram(0xC4E0, 2), 0xC4E0)
    open_tools(RESTORE)
    console.write(0x02015ADC + 0x401, b"\x01\x00")        # 1 HP, no MP
    console.press("A", 4, 20)
    compare("restored")
    report.picture(console.screen(), "psi_tools_restored")

    open_tools(ITEM)
    for number in range(64):                              # every thing of the game
        if number % 8 == 0:
            report.picture(console.screen(), f"psi_tools_item_{number + 1:02}")
        if number % 2 == 0:
            step("A")
        step("RIGHT")
    compare("a full bag")

    for gate in range(20):
        open_tools(GO)
        for _ in range(gate):
            step("RIGHT")
        console.press("A", 4, 2)
        report.data(f"gate {gate}", game.ram(0xC300, 0x18), 0xC300)
    for enemy in (1, 2, 0x49):
        open_tools(FIGHT)
        for _ in range(0x49 - enemy if enemy > 30 else enemy - 1):
            step("RIGHT" if enemy < 30 else "LEFT")
        if enemy > 30:
            step("LEFT")
        console.press("A", 4, 20)
        report.data(f"enemy {enemy}", game.ram(0xC2E6) + game.ram(0xC3C2, 1), 0xC2E6)

    console.restore(field)
    game.set_finished(games.build_kind(rom_path) == "P")
    console.run(2)
    game.open_menu()
    step("DOWN")
    console.press("A", 4, 30)
    console.press("UP", 4, 14)
    report.picture(console.screen(), "psi_tools_finish_production" if games.build_kind(rom_path) == "P" else "psi_tools_finish")
    if games.build_kind(rom_path) == "T":
        console.press("A", 4, 20)
        report.data("finished mark", console.read(games.SAVE_MEMORY + games.FINISHED_MARK, 6))


def check_new_game_plus(report, rom_path):
    save = games.with_finished_mark(games.PhantasyStar1.strong_save(2, games.PhantasyStar1.strong_save(5)), 1)
    game = games.PhantasyStar1.at_field(rom_path, save)
    console = game.console
    console.run(240)                                      # the menu opens by itself
    report.picture(console.screen(), "psi_plus_offer")
    offer = console.state()

    console.press("DOWN", 4, 14)
    console.press("DOWN", 4, 14)
    report.picture(console.screen(), "psi_plus_second_save")
    console.press("A", 4, 240)
    report.data("after yes", game.ram(*SAVED), SAVED[0])
    game.set_finished(True)
    game.open_menu()                                      # the others get their things when they join
    console.press("DOWN", 4, 14)
    console.press("A", 4, 30)
    console.press("DOWN", 4, 10)
    for _ in range(3):
        console.press("RIGHT", 6, 18)
    console.press("A", 4, 20)
    report.data("after yes, everybody has joined", game.ram(*SAVED), SAVED[0])

    console.restore(offer)
    console.press("A", 4, 240)
    report.data("after no", game.ram(*SAVED), SAVED[0])
    game.open_menu()
    report.picture(console.screen(), "psi_menu_with_plus")
    console.restore(offer)
    console.press("B", 4, 240)
    report.data("after button 1", game.ram(*SAVED), SAVED[0])
