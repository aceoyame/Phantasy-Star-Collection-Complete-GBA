# Tests

A test plays a game: it presses buttons in an emulator without a window, looks into the game's memory, and compares pictures and memory with the expected ones.

## Once

```
sudo apt install git make g++ python3-pil python3-numpy
sh tests/build_vbam.sh
```

This builds the VBA-M core as a library. If you have one already, put its path into the environment variable `PSC_VBAM_CORE`.

## Running

```
python3 tests/run.py ROM.gba
python3 tests/run.py ROM.gba -t nei
python3 tests/run.py ROM.gba -t options      any ROM; -t can be given more than once
```

The complete suite needs a separate set of private comparison images, memory records and saves. Without those, missing references are reported as failures. Do not use the candidate as its own reference. To capture images separately while running live assertions, try `python3 tests/check_candidate.py ROM.gba captures dungeon_map_options menu_rows`. Cases that compare saved memory still require their reference JSON.

| Test | What it does |
|---|---|
| test_adventures | all eight adventures: quiet at the start, every way through the save menu |
| test_debug_menus | the debug menus open when they should: always in a test build, after the end of the game in a production build |
| test_options | II and III: every value of every option |
| test_psii_debug, test_psiii_debug | every row of the debug menus |
| test_psii_nei | the whole way to save Nei through its tools, and all scenes |
| test_psii_nei_first_game | the same in a first game without any tool or button: 19 talks, the fight, the Clone Labs, with both scripts |
| test_dungeon_map | walks through a dungeon of I to IV: what is kept and shown is where the party was |
| test_dungeon_map_options | the switch in all four options, and START, L and R in IV |
| test_dungeon_map_store.c | the records alone, on the PC (command below) |
| test_generations_1, _2 | the option, the menus, tasks at home |
| test_menu_rows | the row Talk in the own menus of I and II, with every state of the option; all other rows and windows are as before |
| test_people | what the people in the towns of I and II say with the pack: every answer of every person, when its conditions are given and never otherwise |
| test_generations_pack | every entry of the pack: `verify_generations.py` does the same with a line for each and can keep pictures |
| test_new_game_plus_2_3 | II and III: offer, choice of the save, what comes along |
| test_psiv_menu_help | IV: descriptions of options and debug rows, also after a debug battle |
| test_psiv_new_game_plus | IV: offer and taking over |
| test_psi_menu, test_gaiden_menu | I and Gaiden: tools and New Game Plus |

## When a test fails

- *"the picture differs: tests/results/NAME.png"*: compare it with `tests/expected/NAME.png`. `python3 tests/sheet.py both.png 2 tests/expected/NAME.png tests/results/NAME.png` puts them side by side.
- *"... bytes differ (C52E: 02 instead of 01)"*: the work memory of the game, with the addresses of the original machine.
- If the new result is right: `python3 tests/run.py ROM.gba -t NAME --accept` makes it the expected one.

## Writing one

A test is a file `test_NAME.py` with a function `run(report, rom_path)`:

```python
from psc.games import PhantasyStar2

def run(report, rom_path):
    game = PhantasyStar2.at_field(rom_path)              # the hero can walk
    game.open_menu()                                     # START
    report.picture(game.console.screen(), "my_menu")
    game.console.press("A", hold=4, wait=20)
    report.equal(game.ram(0xC00A, 2), b"\x00\x01", "level of the hero")
```

`psc/console.py` is the emulator, `psc/games.py` knows the way to the first free moment of each game and where its memory is, `psc/report.py` compares and prints.

## A second emulator

The optional mGBA probe requires probe.so and libmgba.so in the same folder. Supply it with `--mgba /path/to/probe.so`. The VBA-M core above works without that probe.

## The portable version

Use the [desktop build instructions](../README.md) and pass the matching ROM and core to the tests.

```
python3 tests/run.py ROM.gba --portable work/pc/phantasy_star_libretro.so
```

It is a libretro core like the emulator, so the same `Console` drives it. A test that can do without II, III and IV says `PORTABLE = True` at its top. The memory of the games has to be the same as on the GBA; pictures are larger and have their own folder, `expected/portable/`.

The chips compute many samples at once, and one by one. Both ways have to give the same numbers:

```
cd source/portable/test && gcc -O2 -o /tmp/fm_chip_runs fm_chip_runs.c ../sound/ym2612.c ../sound/ym2413.c -lm && /tmp/fm_chip_runs
```

`source/portable/test/front_3ds_runs.c` plays the part of a Nintendo 3DS for `front/main_3ds.c`, on an ordinary computer. How to use it is at its top.

## The DS program

```
tests/nds/build.sh                                         once: the core of melonDS as tests/nds/libds.so
python3 tests/nds/run.py work/phantasy_star.nds ROM.gba    what only this program has: lower screen, large picture, saving, caches
python3 tests/nds/run.py work/phantasy_star.nds ROM.gba -t gaiden_menu -t psi_menu
```

`melonds.patch` and `ds_console.cpp` are used together with melonDS and under its licence, the GPL 3.

The last line runs tests of this folder in the DS program: the menus, battles and saves of the collection have to do the same there. It is slow, about 80 pictures in a second. `arm9.elf` of the same build has to lie beside the program (`source/nds/build.sh` puts it there).

## mGBA

```
python3 tests/run.py ROM.gba --mgba tests/emulator/mgba/probe.so
```

The same tests in the other emulator. What the games have in memory is compared; pictures are kept in `results/mgba/` and not compared, because mGBA has other colours. `emulator/mgba/probe.c` is the source of the library.

## The records of the map without a ROM

```
cc -DPORTABLE -O2 -ffunction-sections -fdata-sections -Iaudit/stubs -Isource/ingame -Isource/portable/collection -Isource/portable/m68000 \
   tests/test_dungeon_map_store.c source/ingame/dungeon_map.c -Wl,--gc-sections -o map_store_test && ./map_store_test
```

## Memory as on a real GBA

```
python3 tests/run.py ROM.gba --noise 1
```

An emulator switches a GBA on with zeros in its memory. A real one has something else there, above all after the menu of a flash cartridge. With `--noise` all memory holds random bytes at power-on.

## Looking over the program's shoulder

`tests/deep/` has a patch for the VBA-M core, which then notes what a program should not do: reads and writes where nothing is, functions that return with other registers than they were called with, memory that two parts of the program use, forced blank, the depth of the stack.

```
sh tests/build_vbam.sh
sh tests/deep/build.sh
python3 tests/deep/fights_4.py ROM.gba BASE.gba            every enemy of IV once, with random commands
python3 tests/deep/fights_4.py ROM.gba BASE.gba --bosses --team 2
```

`tests/deep/watcher.py` can be used with any other play, too; its head says how. What it finds in IV today is on purpose: registers in 087F9000, 088F7BCC, 08BEE7A4, 08BEE7C0, 08ED2A4E and 0905F5A4, reads of 040000B4 at 08C7E700 and 08C7E74C (after a lost fight only). In I to III and Gaiden the translated programs keep numbers of the old processors in r4 to r11, so most of what it says about registers there means nothing.
