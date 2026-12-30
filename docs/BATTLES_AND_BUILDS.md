# Battle choices of Phantasy Star IV, and how to build

## The three ROMs

| File | Battles of IV |
|---|---|
| `PSC_R26-mainline-resized.gba` | Mainline as it was: everything at three quarters, battlefields squeezed to the screen |
| `PSC_R26-stage26-scaled.gba` | Stage26 as it was: everything at the size of the original |
| `PSC_R26-merged-experiment.gba` | Stage26, with Mainline's battlefield in The Edge, and Igglanova at full size in the story too. **The owner's choice for 1.0** |

`-production` in a name: debug menus open with New Game Plus only. Without it they are always open.
Only an explicit `--no-generations` build gets `-original-scripts`. The normal build includes both Generations scripts and adds `-verbatim-5ae4fbbac78a` before `-production`.

## Commands

```
python3 source/build.py BASE OUT                                  the Mainline and Stage26 pair
python3 source/build.py BASE OUT --preset merged-experiment       the merged ROM
python3 source/build.py BASE OUT --production [--preset ...]      for players
python3 source/build.py BASE OUT --no-generations                 build the pair without Script
python3 source/build.py BASE OUT --all-combinations               every combination that exists, for tests
python3 source/build.py BASE OUT --plan-only                      checks the inputs and writes the report only
```

BASE holds `PSC_0608_FM_R2_MAINLINE.gba` and `PSC_0608_FM_R2_STAGE26.gba`. If one is missing, the ROMs that need it are not built and `build*.json` names it. Compiler: arm-none-eabi-gcc 14.2; another version makes other bytes.

Desktop: `python3 source/portable/build_portable.py ROM OUT program libretro [--windows] --originals DIR`. DIR holds the cartridges of II, III and IV; a game without its cartridge is left out and the report says so. The desktop version draws battles from the original data at full size, whatever the GBA ROM does. A desktop build accepts only the ROM that it was built from.

Nintendo 3DS: the same command with `--3ds`, see [NINTENDO_3DS.md](NINTENDO_3DS.md). The program was never run on a console.

Nintendo DS: `source/nds/build.sh`, see [NINTENDO_DS.md](NINTENDO_DS.md). It does not depend on the ROM. The program was never run on a console.

## Single choices

| Option | Values |
|---|---|
| `--battle-backgrounds` | mainline, stage26 |
| `--normal-enemies` | mainline, stage26 |
| `--party-render-size` | resized, scaled |
| `--bosses` | mainline, stage26 |
| `--edge-backgrounds` | mainline, stage26, inherit |
| `--output` | name of the file |

**Two limits, because one fight has one layout:** ordinary enemies and the party must have the same size, and full-size enemies need full-size bosses. Any other combination stops with a message.

The directive of 28 December described merged-experiment with small ordinary enemies and a small party. The owner changed that the same day: everything at Stage26's size. The first idea exists as the preset `proportional`.
