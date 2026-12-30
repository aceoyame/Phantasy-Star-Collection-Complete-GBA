"""Phantasy Star IV: every enemy once, with random commands.  Needs a ROM with open debug menus and the save psiv_level_60.sav.

    python3 deep/fights_4.py ROM [BASE] [--bosses] [--team 0-6] [--part 0 --of 8]
"""
import argparse
import collections
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..")]
import watcher                                                              # noqa: E402  (before psc)
from psc import games                                                       # noqa: E402

ENEMIES, BOSSES, TURNS = 153, 40, 300
STOPPED = 0x403                                                             # the game's own screen of one colour, for ever
DEBUG_ROW = 4


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("rom")
    parser.add_argument("base", nargs="?")
    parser.add_argument("--bosses", action="store_true")
    parser.add_argument("--team", type=int, help="number in READY TEAMS")
    parser.add_argument("--part", type=int, default=0)
    parser.add_argument("--of", type=int, default=1)
    args = parser.parse_args()

    with open(os.path.join(HERE, "..", "saves", "psiv_level_60.sav"), "rb") as file:
        game = games.PhantasyStar4.at_field(args.rom, file.read())
    console, dice = game.console, random.Random(args.part)
    if args.team is not None:
        game.open_menu(row=DEBUG_ROW)
        for button, times in (("A", 1), ("UP", 1), ("A", 1), ("DOWN", args.team), ("A", 1), ("B", 5)):
            for _ in range(times):
                console.press(button, 4, 60)
    game.open_menu(row=DEBUG_ROW)
    for button in ("DOWN", "A") + (("DOWN",) if args.bosses else ()) + ("A",):
        console.press(button, 4, 60)
    listed, ends = console.state(), collections.Counter()
    watcher.start(console, args.rom, args.base)
    for number in range(BOSSES if args.bosses else ENEMIES):
        console.restore(listed)
        console.press("DOWN", 4, 10)
        listed = console.state()
        if number % args.of != args.part:
            continue
        console.press("A", 4, 200)
        end, before, same = "goes on", None, 0
        for turn in range(TURNS):
            console.press(dice.choices(("A", "DOWN", "RIGHT", "LEFT", "UP", "B"), (10, 2, 3, 1, 2, 1))[0], 4, dice.choice((8, 16, 30)))
            if console.half(0x04000000) == STOPPED:
                end = "STOPPED"
                break
            if turn % 25 == 0:
                now = console.read(0x02000000, 0x40000)
                same, before = same + 1 if now == before else 0, now
                if same >= 2:
                    end = "HANGS"
                    break
        ends[end] += 1
        if end != "goes on":
            print(f"enemy {number}: {end}")
    print(dict(ends))
    watcher.show(console)


if __name__ == "__main__":
    main()
