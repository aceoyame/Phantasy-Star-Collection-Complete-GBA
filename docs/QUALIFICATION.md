> Historical R26 notes from before the public Script change. See the README for the current build instructions.

# What was built and tested, 29 December 2026

Everything here ran in emulators, in the desktop core, or under Wine. Nothing ran on a GBA, a Micro, a 3DS, Delta or Windows itself, and no sound was judged by ear. The games were put to the moments in question; nobody played one from beginning to end.

## The ROMs

Each is 33,554,432 bytes, built from a fresh clone; the two for playing and trying were built twice with the same result. Preset `proportional` if the name does not say something else. Pack `5ae4fbbac78a`.

| File | What | CRC32 | SHA-256 |
|---|---|---|---|
| `PSC_R26-proportional-verbatim-5ae4fbbac78a-production.gba` | **for playing** | 9C81904A | `1c9a01e4ffaa24c5e64b925d2d1e626246af57a89832314deeb4d9f277c2e529` |
| `PSC_R26-proportional-verbatim-5ae4fbbac78a.gba` | the same, debug menus open | 8C2A6195 | `2f36a670f2d1d8c423ca4f0f12af06924f183df3cb136e36414304119434ad9b` |
| `PSC_R26-merged-experiment-verbatim-5ae4fbbac78a-production.gba` | preset merged-experiment | 2E429C3A | `f5cb0beed8f42c0f43a93e7bf9ed971d01d90e539d9e94bf72d7232ab0e7b877` |
| `PSC_R26-mainline-resized-verbatim-5ae4fbbac78a.gba` | the lane as it always was, with the new parts; debug menus open | 1F9F7683 | `f606d12580fe31d646d54bb64a7c705dcd446c49a952f24c1e9ea0720d450617` |
| `PSC_R26-stage26-scaled-verbatim-5ae4fbbac78a.gba` | the lane as it always was, with the new parts; debug menus open | D724BAB5 | `7644ec5eb890a6f2972955f05536f1ee599879132ca66726247c5fa1b0f0b79d` |
| `PSC_R26-mainline-resized-verbatim-5ae4fbbac78a-production.gba` | the same for playing | 0F34875C | `a69b23857e0227bb8d75db6b5055c50e79ea7653ee934cd164116a07c86e1912` |
| `PSC_R26-stage26-scaled-verbatim-5ae4fbbac78a-production.gba` | the same for playing | E1503C53 | `16485547e6686dfe0b6d776bafbcf160058a714e15230eb414f03fd7bfd782f7` |
| `PSC_R26-proportional-original-scripts-production.gba` | without the option Script | 90C74FA5 | `e0b1464c0111ed9cd475652e8d0958908ceeb036c97d5df779a11d3ff10a74aa` |

Programs for Windows and the Nintendo 3DS, made from the production ROM. They take only that ROM:

| File | CRC32 | SHA-256 |
|---|---|---|
| `phantasy_star.exe` | 870FCDA4 | `0d6f577ada0afe9a491c690d3299691a933a38ed620591faf000972bae7bd428` |
| `phantasy_star_libretro.dll` | 3A3576FC | `26a16befe4f39c9765d3bfcde877169483734f42947fb1feee1a9124541df776` |
| `phantasy_star.3dsx` | C640E2CD | `5a27b684451f9063c94c1881464bef813d310d77389274aa7455f3000b789a10` |

## Tests of real builds

| Build | Where | Result |
|---|---|---|
| debug | VBA-M | all 37 test files pass, pictures included |
| debug | mGBA | all 37 pass (pictures are not compared there) |
| production | VBA-M | all 37 pass; three pictures of its own were looked at and kept (START leads to the options at once; a townsman one step further) |
| production | mGBA | all 37 pass |
| debug | desktop core, Linux | all 28 that can run there pass |
| Mainline lane, debug | VBA-M | the 13 files that concern the new parts pass |
| Stage26 lane, debug | VBA-M | the same 13 pass |
| without the option Script, production | VBA-M | the 12 files that do not need the option pass |
| merged-experiment, production | VBA-M | the 9 files for IV, the map, the townspeople and the menu rows pass |
| Windows program | Wine 9 | started; title, launcher, first menus of I; F2 and F11 |
| Nintendo 3DS program | - | never started; what was checked instead is in `docs/NINTENDO_3DS.md` |

The expected pictures were made anew from the last build before the map (60 scenes), and every picture that is different now was looked at: rows for Dungeon Map, Talk in the menus of the games themselves, START instead of L in a text of IV.

**What the new tests look at:**

- **People in the towns:** the words in the ROM are those of the pack; all 410 answers of I (the program on this computer, with checks for bad memory use) and 375 of 376 of II (in the running game) are heard under the right conditions. Every text number of I was also asked for in the running game at six moments of the story: the game goes on as with the original script.
- **White and black in IV:** all 150 events that the debug menu can start, in the GBA version and in the original program: `docs/DEEP_PASS.md`.
- **Script:** every word of all 194 filled entries was read out of the ROM and compared with the pack; each was started at its place and read to its last page, and the game went on. Without the thing that it asks for, and with ORIGINAL, it stays silent. Rewards arrive once.
- **Discs:** all 2,030 records of the two discs were unpacked again and are the same as those of the pack's index.
- **Talk in the menus:** `menu_rows`: the row is there with Script: Generations only; every other row and window of these menus looks and works as before.
- **Map:** what is kept and shown is where the party walked, in all four games; floors, options, foreign save memory, the first version of the records.
- **Nei:** first game, no tool, no button for it, both scripts: 19 talks, each at its place, the fight together, her fall, the call of the Clone Labs, back in the party. Programs also played II at random with
  her in every state, about 450,000 pictures.
- **Desktop version:** pictures and sound of all 14 games (2,400 pictures each) are the same as before it was made faster; the FM chips with 100,000 random writes each.
- **IV:** START, R and L with the map on and off, in dungeons, outside and in a vehicle.

`audit/run_fixed_regressions.sh`, `audit/run_second_pass.sh`, `audit/run_input_regressions.sh` and `tests/test_dungeon_map_store.c`: all pass.

## Repeat it

```
python3 source/build.py BASE OUT/production --production --preset proportional
python3 tests/run.py OUT/production/ROM.gba
python3 tests/run.py OUT/production/ROM.gba --mgba tests/emulator/mgba/probe.so
python3 source/portable/build_portable.py ROM OUT/pc program libretro --originals CARTRIDGES
python3 tests/run.py ROM --portable OUT/pc/phantasy_star_libretro.so
```

arm-none-eabi-gcc 14.2.1 (another version makes other bytes), z80asm 1.8, x86_64-w64-mingw32-gcc 13. The tests need the emulators in `tests/emulator` and the example saves in `tests/saves`, which are not in the source packages. The qualification of the release candidate before this work: `docs/logs/QUALIFICATION_R26_RC.md`.
