"""The eight text adventures of PSII: quiet when they open, and every way through the save menu.

One game after the other is played from power-on to the first command.
"""
import numpy as np

from psc.games import TextAdventure

PORTABLE = True                               # the portable version can do this, too
LOUD = 3000                                   # of 32,768; the noise that R4 to R9 had reaches 17,000
SAVE_GAME, LOAD_GAME, DELETE_SAVE, HOW_TO_PLAY = range(4)


def run(report, rom_path):
    for number in range(len(TextAdventure.NAMES)):
        if not report.portable:                          # there the music begins at once
            check_opening(report, rom_path, number)
        check_saves(report, rom_path, number)


def check_opening(report, rom_path, number):
    game = TextAdventure(rom_path, number)
    game.open_from_launcher()
    game.console.sound = []
    game.console.run(90)
    sound = np.abs(np.frombuffer(b"".join(game.console.sound), np.int16).astype(int))
    report.check(sound.max() < LOUD, f"{game.name}: noise of {sound.max()} while the game opens")


def blocks(game):
    """The blocks of the save memory that hold a save: (game, age, block)."""
    memory = game.console.save_memory()[game.SAVES:game.SAVES_END]
    return [(memory[at + 1] & 15, memory[at + 2], at // 256) for at in range(0, len(memory), 256) if memory[at] == ord("T")]


def choose(game, row):
    """This row of the menu.  Opens the window if it is not open; the first row is always chosen at the beginning."""
    if not game.save_window_is_open():
        game.console.press("START", 5, 20)
    for _ in range(row):
        game.console.press("DOWN", 5, 10)
    game.console.press("A", 5, 20)


def answer(game, yes):
    """The questions stand on NO."""
    if yes:
        game.console.press("DOWN", 5, 10)
    game.console.press("A", 5, 20)


def check_saves(report, rom_path, number):
    game = TextAdventure(rom_path, number)
    console, name = game.console, game.name

    def check(condition, message):
        return report.check(condition, f"{name}: {message}")

    game.play_to_instructions()
    check(not game.save_window_is_open(), "the window must not open at the start without a save")
    console.press("START", 6, 60)
    if not check(game.read_on(), "no command prompt"):
        return
    empty, story = console.save_memory(), game.story()

    # nothing saved yet
    console.press("START", 5, 20)
    report.picture(console.screen(), f"{name}_menu")
    choose(game, LOAD_GAME)                              # "no save yet"
    console.press("A", 5, 20)
    console.press("B", 5, 20)
    check(not game.save_window_is_open() and game.waits_for_command(), "B must close the window")
    check(console.save_memory() == empty, "something was stored without a save")
    check(game.story() == story, "the window changed the game")

    # save
    choose(game, SAVE_GAME)
    report.picture(console.screen(), f"{name}_saved")
    console.press("A", 5, 30)
    check([block[:2] for block in blocks(game)] == [(number, 1)], f"one save expected, found {blocks(game)}")
    first = console.save_memory()
    outside = [i for i in range(len(first)) if first[i] != empty[i] and not game.SAVES <= i < game.SAVES_END]
    check(not outside, "the save memory of other games was changed")

    # something happens in the story, then the save comes back
    for offset, value in ((0xC00C, 7), (0xC00E, 4321), (0xAC00 + 26 * 3 + 16, 1), (0xAC00 + 26 * 70 + 4, 0x8000)):
        console.write(0x02000288 + offset, value.to_bytes(2, "little"))
    changed = game.story()
    choose(game, LOAD_GAME)
    answer(game, yes=False)
    check(game.story() == changed, "NO must not load")
    choose(game, LOAD_GAME)
    answer(game, yes=True)
    console.run(60)
    check(game.read_on(), "no command prompt after loading")
    check(game.story() == story, "the loaded game is not the saved one")

    # replacing a save keeps one valid block, one generation younger
    choose(game, SAVE_GAME)
    answer(game, yes=False)
    check(console.save_memory() == first, "NO must not replace the save")
    choose(game, SAVE_GAME)
    answer(game, yes=True)
    console.press("A", 5, 30)                            # "game saved"
    check([block[:2] for block in blocks(game)] == [(number, 2)], f"one younger save expected, found {blocks(game)}")
    saved = console.save_memory()

    # after power-off: CONTINUE
    game = TextAdventure(rom_path, number, saved)
    game.play_to_instructions()
    if check(game.save_window_is_open(), "CONTINUE is not offered"):
        report.picture(game.console.screen(), f"{name}_continue")
        game.console.press("A", 6, 60)
        check(game.read_on(), "no command prompt after CONTINUE")
        check(game.story() == story, "CONTINUE does not bring back the saved game")
        check(game.console.save_memory() == saved, "CONTINUE changed the save memory")

        # delete
        choose(game, DELETE_SAVE)
        answer(game, yes=False)
        check(game.console.save_memory() == saved, "NO must not delete")
        choose(game, DELETE_SAVE)
        answer(game, yes=True)
        check(not blocks(game), "the save is still there")

    # a damaged save is refused
    if number == 0:
        damaged = bytearray(saved)
        damaged[game.SAVES + 256 * [i for i in range(11) if saved[game.SAVES + 256 * i] == ord("T")][0] + 20] ^= 0x40
        game = TextAdventure(rom_path, number, damaged)
        game.play_to_instructions()
        check(game.save_window_is_open(), "a damaged save is not reported")
        report.picture(game.console.screen(), f"{name}_damaged")
        game.console.press("A", 6, 60)
        check(game.read_on() and game.story() == story, "NEW GAME after a damaged save")
