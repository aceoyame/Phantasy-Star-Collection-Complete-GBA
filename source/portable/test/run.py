#!/usr/bin/env python3
"""Compares the portable version with the original programs.  It needs about two minutes, with II, III and IV five.

    python3 run.py COLLECTION.gba OUT_DIR             after  build_portable.py COLLECTION.gba OUT_DIR test

    instructions   thousands of random instructions of the 68000, translated and in a reference processor (m68000_cases.py)
    FM chip        the sound chip of the Mega Drive against another emulator's sound (fm_chip.c)
    games          every game with random buttons, translated and in a reference processor, line by line (lockstep.c, lockstep_md.c)
"""
import os
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
from build_portable import reference_68000                # noqa: E402
from programs import ADVENTURES                           # noqa: E402

GCC = os.environ.get("CC", "gcc")
SEEDS = (1, 2)
FRAMES = 12000
INTO_THE_STORY = "300 S:6:300 S:6:400 A:6:300"            # keys that lead an adventure past its title

# II, III and IV, if they were built: the keys go through the title and the long talks before the hero can walk.
LONG_FRAMES = 30000
LONG_STORIES = {
    "psii": "780 S:6:100 S:6:100 A:6:200 A:6:200 A:6:60 D:4:20 D:4:20 D:4:20 r:4:20 r:4:20" + " A:6:120" * 60,
    "psiii": "900" + " S:6:120" * 3 + " A:6:120" * 60,
    "psiv": "900" + " S:6:120" * 3 + " A:6:120" * 60,
}


def compare_instructions(out, seed):
    folder = os.path.join(out, f"cases_{seed}")
    os.makedirs(folder, exist_ok=True)
    subprocess.run([sys.executable, os.path.join(HERE, "m68000_cases.py"), folder, str(seed), "4000"], check=True, stdout=subprocess.DEVNULL)
    program, m68000 = os.path.join(folder, "m68000_cases"), os.path.join(HERE, "..", "m68000")
    subprocess.run([GCC, "-O0", "-w", f"-I{m68000}", f"-I{folder}", "-o", program, os.path.join(HERE, "m68000_cases.c"),
                    os.path.join(folder, "cases.c"), os.path.join(m68000, "m68k.c"), os.path.join(m68000, "interpreter.c"),
                    *reference_68000(out), "-lm"], check=True)
    return [program, os.path.join(folder, "cases.bin"), "6", str(seed)]


def compare_fm_chip(out):
    program = os.path.join(out, "fm_chip")
    subprocess.run([GCC, "-O2", "-o", program, os.path.join(HERE, "fm_chip.c"), os.path.join(HERE, "..", "sound", "ym2612.c"), "-lm"],
                   check=True)
    return [program]


def originals_in(out):
    """Those of II, III and IV whose cartridge images were there when the version in this folder was built."""
    with open(os.path.join(out, "originals.h"), encoding="ascii") as header:
        text = header.read()
    return [game for number, game in enumerate(LONG_STORIES, 2) if f"HAS_PHANTASY_STAR_{number} 1" in text]


def comparisons(rom, out):
    """Name and command of every comparison."""
    for seed in SEEDS:
        yield f"instructions, seed {seed}", compare_instructions(out, seed)
    yield "FM chip", compare_fm_chip(out)
    for seed in SEEDS:
        for game in ("psi", "adventure", "gaiden"):
            command = [os.path.join(out, "lockstep"), rom, game, str(FRAMES), str(seed)]
            yield f"{game}, seed {seed}", command
            if game != "adventure":                       # it has no menu that this would open
                yield f"{game}, finished once, seed {seed}", [*command, "--finished"]
        for game in ADVENTURES:
            yield f"{game}, seed {seed}", [os.path.join(out, "lockstep_md"), rom, game, str(FRAMES), str(seed), "--keys", INTO_THE_STORY]
        for game in originals_in(out):
            yield f"{game}, seed {seed}", [os.path.join(out, "lockstep_md"), rom, game, str(LONG_FRAMES), str(seed), "--keys", LONG_STORIES[game]]


def run(name, command):
    start, result = time.time(), subprocess.run(command, capture_output=True, text=True, check=False)
    lines = result.stdout.strip().splitlines() or ["no answer"]
    print(f"  {'FAIL' if result.returncode else 'pass'}  {name:32} {time.time() - start:6.1f} s   {lines[-1][:90]}", flush=True)
    if result.returncode:
        print("        " + "\n        ".join(lines[:12]))
    return result.returncode == 0


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    rom, out = map(os.path.abspath, sys.argv[1:])
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        good = list(pool.map(lambda job: run(*job), list(comparisons(rom, out))))
    print(f"{sum(good)} of {len(good)} comparisons without a difference")
    return 0 if all(good) else 1


if __name__ == "__main__":
    sys.exit(main())
