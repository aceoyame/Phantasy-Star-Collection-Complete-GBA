"""Phantasy Star I: a lit dungeon is drawn in time.  The native code of the GBA version once lost a third of the pictures there."""
from psc import games

PICTURES = 0x0203E004                                      # the engine counts the pictures of the 8-bit machine here
LAMP, DUNGEON_BEGINS, DUNGEON = 0x39, 10, 11
PROGRAM_RAM = 0x02015ADC
FRAMES, MOST_LATE = 240, 8


def run(report, rom_path):
    game = games.PhantasyStar1.at_field(rom_path)
    console = game.console

    def put(address, *values):
        console.write(PROGRAM_RAM + (address & 0x1FFF), bytes(values))

    put(0xC4C0, LAMP)
    put(0xC4E2, 1)                                         # one thing in the bag
    put(0xC30C, 0xE1, 0)                                   # place, dungeon
    put(0xC30A, 0)                                         # direction
    put(0xC202, DUNGEON_BEGINS)
    console.run(200)
    report.equal(game.ram(0xC202)[0], DUNGEON, "the party is in a dungeon")
    inside = console.state()
    for sound, name in ((1, "FM"), (0, "PSG")):
        for button in ("UP", "LEFT", "RIGHT"):
            console.restore(inside)
            put(0xC000, sound)
            console.run(120)
            first = console.word(PICTURES)
            console.run(FRAMES // 2, button)
            console.run(FRAMES // 2)
            late = FRAMES - (console.word(PICTURES) - first)
            report.check(late <= MOST_LATE, f"{name}, {button}: {late} of {FRAMES} pictures came too late")
