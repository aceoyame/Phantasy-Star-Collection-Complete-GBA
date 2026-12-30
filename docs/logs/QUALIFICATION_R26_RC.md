# What was built and tested, 28 December 2026

The hashes and emulator results below describe the **incoming** R26 handoff, before the script-label/import correction. They are not qualification for the new source. See [VERBATIM_SCRIPT_PACK.md](VERBATIM_SCRIPT_PACK.md) and [SCRIPT_IMPORT_QA.md](SCRIPT_IMPORT_QA.md) for new, limited tests.

Everything here ran in emulators, or under Wine. Nothing ran on a GBA, a Micro, Delta or Windows itself, and no sound was judged by ear.

## The ROMs

Each is 33,554,432 bytes. All were built twice, the second time from a fresh clone, with the same result.

| File | What | CRC32 | SHA-256 |
|---|---|---|---|
| `PSC_R26-merged-experiment-production.gba` | **for 1.0** | 9FB37A3A | `5d22867635372e3ed9713c281b44b525b2c897717c676e98a7f2f425788a6d4f` |
| `PSC_R26-merged-experiment.gba` | the same, debug menus open | 54FF3270 | `082fe602a8e0b035050340a7e9df550041a98975f3a6dabf9a8cf81d321db5b1` |
| `PSC_R26-mainline-resized-production.gba` | Mainline | CDFB1747 | `d50132c45a871c57d97065699ed6e7b9776108052acf61caf2a17aa9c7c81511` |
| `PSC_R26-mainline-resized.gba` | Mainline, debug menus open | 06B75F0D | `422400a55dbc66e0be863c464a1f64b3bae8d8aea2b6e20fd7d07c54006379da` |
| `PSC_R26-stage26-scaled-production.gba` | Stage26 | 4FC3B822 | `51f681727999ce94f0e119c4edb239e9fda4b220aeb29aad541167367157c6d2` |
| `PSC_R26-stage26-scaled.gba` | Stage26, debug menus open | 848FF068 | `db9c8d40fd93d36838b3ed29f3636fa67f6719d8560a1acef811968bc2b82ee8` |

Built without the option Script, both lanes are R26 byte for byte:

| File | CRC32 | R26 as recorded before | |
|---|---|---|---|
| `PSC_R26-mainline-resized-original-scripts.gba` | 204D0A0F | 204D0A0F | same |
| `PSC_R26-stage26-scaled-original-scripts.gba` | 1CF31E19 | 1CF31E19 | same |
| `PSC_R26-mainline-resized-original-scripts-production.gba` | C3812BA3 | C3812BA3 | same |
| `PSC_R26-stage26-scaled-original-scripts-production.gba` | 49B526C5 | 49B526C5 | same |

Desktop programs, built from the merged production ROM. They take only that ROM:

| File | CRC32 | SHA-256 |
|---|---|---|
| `phantasy_star.exe` | 879BA033 | `8b87e64a75fecbf7815b50bfe49fd0726286851ad596e44f8441cc094f2d099d` |
| `phantasy_star_libretro.dll` | 069F1C66 | `38a1eab011fb43a45e20f67dd68a5c6a7b41b2c98faeda42eb3c913f9dffeedf` |
| `phantasy_star` | 8987DF10 | `b6899c59ef5f6ae6296c42d6aff580474d42b39633fdf8ad38e58a23daa292b5` |
| `phantasy_star_libretro.so` | 273586E3 | `d295b7085eac1d887f64188f3834b82347961742c095ba00a75a8b3d8c4a37d3` |

## Missing inputs

None. Both R2 base ROMs, the cartridges of II, III and IV, and all eight text adventures were there and had the expected hashes. With a cartridge missing, the desktop build leaves that game out: tried without IV.

## Tests of real builds

| Build | Where | Result |
|---|---|---|
| merged, production | VBA-M | 26 test files, about 2,700 checks, all pass |
| merged, test | VBA-M | 26 test files, about 2,750 checks, all pass |
| merged, production | mGBA | 26 test files, 2,304 checks of memory, all pass. Pictures are not compared there |
| merged, production | desktop core, Linux | 22 test files, 2,674 checks, all pass |
| Mainline, test | VBA-M | 27 test files, 2,768 checks, all pass |
| Stage26, test | VBA-M | 27 test files, 2,768 checks, all pass |
| Mainline and Stage26, production | none | built, not run through the kit |
| Windows program | Wine 9 | started; title, both launcher pages, Phantasy Star I |
| Linux program | X server without a screen | started; title, both launcher pages |

In the production ROM, 7 menu pictures were new on purpose (no row Debug, a row Script). They were looked at and then became the expected ones. The same holds for 47 pictures of the test ROM: rows for Script, and townspeople one step further.

**What the new tests look at:**

- `generations_1`, `generations_2`: every talk and scene, page by page; the option; that ORIGINAL writes nothing; tasks at home over many battles; full baggage room.
- `improved_3`: 534 of the 542 texts with English names, every fifth with Japanese ones, line by line. Not told: four into which the game puts a name or a number, and four that the man in the village does not tell in the original either.
- `launcher`: the desktop version shows the GBA's title and all 15 list pages dot by dot.

**By hand, with scripts, not in the kit:**

- All four endings of III with SCRIPT: IMPROVED (VBA-M).
- The opening of IV with its story picture, then the field, in both cores.
- 36 long fights of IV, half in each core: about 130 members fell, nobody was missing longer than one attack (123 frames).
- Battles of the merged ROM against Stage26, all ordinary enemies and bosses, in both cores: the same but for The Edge.
- III: 61 places with random input; the buffer of the new texts was never overwritten.

## Tests of the source only

`audit/run_fixed_regressions.sh` (13 runs), `audit/run_second_pass.sh` (8 runs) and `audit/run_input_regressions.sh`: all pass. They use made-up memory and records, not games.

## Repeat it

```
python3 source/build.py BASE OUT/production --production --preset merged-experiment
python3 tests/run.py OUT/production/PSC_R26-merged-experiment-production.gba
python3 tests/run.py OUT/production/PSC_R26-merged-experiment-production.gba --mgba tests/emulator/mgba/probe.so
python3 source/portable/build_portable.py ROM OUT/pc program libretro --originals CARTRIDGES
python3 tests/run.py ROM --portable OUT/pc/phantasy_star_libretro.so
```

arm-none-eabi-gcc 14.2.1, z80asm 1.8, gcc 13, x86_64-w64-mingw32-gcc 13. The tests need the emulators in `tests/emulator` and the example saves in `tests/saves`, which are in the full project folder and not in this source package.
