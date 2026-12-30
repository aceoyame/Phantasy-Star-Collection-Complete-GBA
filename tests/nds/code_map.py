"""python3 code_map.py CORE ROM OUT GAME FRAMES SEED - plays one game on a GBA with random buttons and adds the code that it ran to the map OUT,
for translator_runs.c.  CORE: a VBA-M core with a function cv_run_map() that returns this map; that change of VBA-M is not in this project.  GAME: I, II, III, IV, G, A or T1 to T8."""
import ctypes
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
core, rom, out, name, frames, seed = sys.argv[1:7]
os.environ["PSC_VBAM_CORE"] = core
from psc import games                                      # noqa: E402

KINDS = {"I": games.PhantasyStar1, "II": games.PhantasyStar2, "III": games.PhantasyStar3, "IV": games.PhantasyStar4,
         "G": games.Gaiden, "A": games.PhantasyStarAdventure}
BUTTONS = "UP DOWN LEFT RIGHT UP DOWN LEFT RIGHT A B A A START L R".split() + [""]


def main():
    luck = random.Random(int(seed))
    if name[0] == "T":
        game = games.TextAdventure(rom, int(name[1:]) - 1)
        game.play_to_instructions()
    else:
        game = KINDS[name](rom, games.PhantasyStar4.example_save() if name == "IV" else None)
        game.play_to_field()
    console = game.console
    start = console.state()
    for turn in range(int(frames) // 20):
        console.run(luck.choice((4, 8, 20, 40)), luck.choice(BUTTONS))
        if turn % 3000 == 2999:                            # not for ever in the same corner
            console.restore(start)
        if turn % 40 == 0 and name in ("I", "II", "III", "IV") and luck.random() < 0.3:
            console.press("SELECT", 4, 10)
            console.press("B", 4, 10)
    library = console._core
    library.cv_run_map.restype = ctypes.POINTER(ctypes.c_uint8)
    ran = bytearray(ctypes.string_at(library.cv_run_map(), 0x1000000))
    print(name, seed, console.frames, "frames,", sum(1 for byte in ran if byte), "half-words of code")
    with open(f"{out}.{name}.{seed}", "wb") as file:
        file.write(ran)


main()
