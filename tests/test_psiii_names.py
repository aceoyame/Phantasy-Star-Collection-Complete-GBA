"""Phantasy Star III: the option NAMES, the people as they are called in the Japanese version, and the texts that the collection corrects."""
import re

import test_psiii_options_at_work as options_at_work
import test_shared_saves
from psc import games
from psc.console import SAVE_MEMORY

PORTABLE = True                               # the portable version can do this, too

ENGLISH, JAPANESE = 0, 1
FLAGS_OF_STORY, SPEAKERS, TEXT_BEING_TOLD = 0xBF00, range(0xC380, 0xCA00, 2), 0xD064
VILLAGE = 90, 624, 800, (11, 16)              # in front of a man who says ...
MARLENA_AWAITS = 0x42E                        # ... this text
OPTIONS = 0x3FD0, 0x3FDF                      # their place in the save memory

# Texts of the story: their distance from the first one in the original and in the GBA version, and the lines with both names
STORY = {
    (0x042E, 0x042E): (["Maia awaits in the", "castle, Prince Rhys."], ["Marlena awaits in the", "castle, Prince Kein."]),
    (0x3798, 0x37A8): (['RYAN "Sorry, Nial. I\'ll', "join you to get Lune.", "I have some parts for", 'your Wren in a chest."', "Ryan joins your party."],
                       ['DAN "Sorry, Lane. I\'ll', "join you to get Lune.", "I have some parts for", "your Searren in a", 'chest." Dan joins your',
                        "party."]),
    (0x3BA0, 0x3BB0): (["Ayn asked Thea to be his", "wife and she accepted.", "Rhys gave the couple his", "blessings as well."],
                       ["Ayn asked Lann to be his", "wife and she accepted.", "Kein gave the couple his", "blessings as well."]),
    (0x4344, 0x4354): (['WREN "Sean, hurry! You', 'must escape!"'], ['SEARREN "Shiin, hurry!', 'You must escape!"']),
    (0x4AD2, 0x4AE1): (["Nial, you must strike a", "blow to save us all!"], ["Lane, you must strike a", "blow to save us all!"]),
    (0x5228, 0x5236): (["I thought Lune died many", "centuries ago."],) * 2,                      # the original says "I though"
    (0x6CD6, 0x6CE2): (['ALAIR "Look out for each', 'other, Aron and Kara."'], ['LUISE "Look out for each', 'other, Ruin and Luna."']),
    (0x7240, 0x724C): (['NIAL "Adan and Gwyn--', "visit our friend Lune.", "He may know what's", 'going on."'],
                       ['LANE "Fuin and Laia--', "visit our friend Lune.", "He may know what's", 'going on."']),
}


def lines_in_window(game):
    """The two lines.  The portable version has an empty one between them, as the original."""
    lines = []
    for address in (0x9AEA, 0x9B52) if game.console.portable else (0x9AB6, 0x9AEA):
        letters = game.ram(address, 0x30)[1::2]
        lines.append(re.sub(" +", " ", "".join(chr(code) if 0x20 < code < 0x7F else " " for code in letters)).strip())
    return lines


def tell(game, place, most=20):
    """The man in the village says the text at this place.  Returns its lines."""
    console, told = game.console, []
    speaker = next(address for address in SPEAKERS if game.ram16(address) == MARLENA_AWAITS)
    game.set_ram(FLAGS_OF_STORY, bytes(0x100))
    game.set_ram16(speaker, place)
    console.press("A", 4, 110)
    for _ in range(most):
        lines = None
        while lines != lines_in_window(game):             # they move
            lines = lines_in_window(game)
            console.run(8)
        told += [line for line in lines if line and line not in told[-2:]]
        if game.ram16(TEXT_BEING_TOLD) == 0:
            break
        console.press("A", 4, 16)
    return told


def check_story(report, rom_path):
    game = games.PhantasyStar3.at_field(rom_path)
    game.go_to(*VILLAGE)
    start = game.console.state()
    for places, texts in STORY.items():
        for names in (ENGLISH, JAPANESE):
            game.console.restore(start)
            game.set_options(names=names)
            report.equal(tell(game, places[not game.console.portable]), texts[names], f"text {places[0]:X}, NAMES {names}")

    # the option is changed during the game
    game.console.restore(start)
    for names in (JAPANESE, ENGLISH):
        game.set_options(names=names)
        report.equal(tell(game, MARLENA_AWAITS), STORY[MARLENA_AWAITS, MARLENA_AWAITS][names], f"NAMES is now {names}")
        while game.ram(options_at_work.WHAT_COMES_NEXT) != options_at_work.FIELD:
            game.console.run(10)


def check_opening(report, rom_path):
    """The option is already set when the game starts."""
    game = games.PhantasyStar3.at_field(rom_path)
    game.set_options(names=JAPANESE)
    save = games.empty_save()
    save[slice(*OPTIONS)] = game.console.read(SAVE_MEMORY + OPTIONS[0], OPTIONS[1] - OPTIONS[0])
    game = games.PhantasyStar3(rom_path, bytes(save))
    game.choose_in_launcher(2)
    expected = ["The legends of Landen,", "your homeland, tell of"]
    for _ in range(80):
        game.console.run(100)
        if lines_in_window(game) == expected:
            break
    report.equal(lines_in_window(game), expected, "the opening begins")
    for _ in range(120):
        game.console.run(20)
        if "Laia" in lines_in_window(game)[0]:
            break
    report.equal(lines_in_window(game), ["the dark witch Laia and", "her hordes of monsters."], "the opening goes on")


def check_pictures(report, rom_path):
    game = games.PhantasyStar3.at_field(rom_path)         # whom shall Rhys marry?
    game.set_options(names=JAPANESE)
    game.set_ram(0xD007, (0x08,))
    game.console.run(222)
    report.picture(game.console.screen(), "psiii_names_choice")

    game = options_at_work.at_door(rom_path, options_at_work.DOORS[0][0], tunnels=1, names=JAPANESE)
    report.picture(game.console.screen(), "psiii_names_door")

    save = test_shared_saves.example("psiii_level_41.sav")
    game = test_shared_saves.continue_3(rom_path, save)
    console = game.console
    game.set_options(names=JAPANESE)
    options_at_work.leave_inn(game)
    start = console.state()
    for button, wait in (("B", 120), ("A", 60), ("RIGHT", 30), ("RIGHT", 30)):
        console.press(button, 5, wait)
    report.picture(console.screen(), "psiii_names_menu")
    console.restore(start)
    options_at_work.ask_for_battle(game)
    options_at_work.wait_for_commands(game)
    console.run(20)
    report.picture(console.screen(), "psiii_names_battle")


def run(report, rom_path):
    check_story(report, rom_path)
    check_opening(report, rom_path)
    check_pictures(report, rom_path)
