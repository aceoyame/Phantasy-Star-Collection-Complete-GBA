"""Phantasy Star II: attack and defense at the beginning of a new game, and the repair of games that began with R9 to R11.

In these releases the first values were computed without the things that everybody wears (source/ingame/ps2_people.c)."""
from psc import games

PORTABLE = True                               # the portable version can do this, too

PERSON, PERSON_SIZE = 0xC000, 64
LEVEL, BARE_ATTACK, ATTACK, DEFENSE = 0x0A, 0x1A, 0x1C, 0x1E
ROUTE_FLAGS, VALUES_ARE_RIGHT = 0xC7E8, 4

# of the original game: attack without things, attack, defense
FIRST_VALUES = [(12, 17, 17), (7, 7, 22), (10, 26, 30), (7, 14, 11), (7, 14, 13), (12, 24, 29), (8, 16, 20), (9, 17, 17)]
DEFENSE_OF_FIRST_THINGS = [7, 10, 18, 7, 7, 18, 12, 8]


def values(game):
    return [tuple(game.ram16(PERSON + PERSON_SIZE * who + field) for field in (BARE_ATTACK, ATTACK, DEFENSE)) for who in range(8)]


def set_values(game, new_values, levels):
    """As if a save with these values had been loaded that no newer release has seen."""
    for who, (level, numbers) in enumerate(zip(levels, new_values)):
        for field, number in zip((LEVEL, BARE_ATTACK, ATTACK, DEFENSE), (level, *numbers)):
            game.set_ram16(PERSON + PERSON_SIZE * who + field, number)
    game.set_ram(ROUTE_FLAGS, bytes(1))
    game.write_tables()


def with_defense(all_values, change):
    return [(bare, attack, defense + more) for (bare, attack, defense), more in zip(all_values, change)]


def run(report, rom_path):
    game = games.PhantasyStar2.at_field(rom_path)
    report.check(values(game) == FIRST_VALUES, f"values at the beginning: {values(game)}")
    report.check(game.ram(ROUTE_FLAGS)[0] & VALUES_ARE_RIGHT, "the values of a new game were not looked at")

    missing = [-defense for defense in DEFENSE_OF_FIRST_THINGS]
    too_low = [(bare, bare, defense) for bare, attack, defense in with_defense(FIRST_VALUES, missing)]
    set_values(game, too_low, [1] * 8)
    report.check(values(game) == FIRST_VALUES, f"values after the repair: {values(game)}")

    # later: the attack has been corrected by the game itself, three people have made levels
    levels = [10, 1, 8, 6, 1, 1, 1, 1]
    grown = with_defense(FIRST_VALUES, [33, 0, 42, 11, 0, 0, 0, 0])
    set_values(game, with_defense(grown, missing), levels)
    report.check(values(game) == grown, f"values after the repair at higher levels: {values(game)}")

    # an unlucky hero is no reason to change anything
    unlucky = with_defense(FIRST_VALUES, [27, 0, 40, 9, 0, 0, 0, 0])
    set_values(game, unlucky, levels)
    report.check(values(game) == unlucky, f"right values were changed: {values(game)}")
