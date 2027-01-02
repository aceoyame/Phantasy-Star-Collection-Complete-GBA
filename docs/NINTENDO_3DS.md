# The collection on the Nintendo 3DS

**No real-console validation yet.** In addition to the original host checks below, an experimental source build was tested in Azahar; see the 2027-01-02 notes.

## Playing

The program is for the Homebrew Launcher, on a console with custom firmware. On the SD card:

```
3ds/phantasy_star/phantasy_star.3dsx     the program
3ds/phantasy_star/collection.gba         the ROM from which it was made, 32 MB, no other one
3ds/phantasy_star/collection.sav         your save, the same file as on the GBA; can be left out
```

The first start checks the ROM; that takes some seconds and happens once. If the ROM is missing or a different one, the lower screen says so and nothing is changed. Sound needs the file
`sdmc:/3ds/dspfirm.cdc` (Rosalina menu, Miscellaneous, "Dump DSP firmware"); without it the games are silent.

| 3DS | GBA |
|---|---|
| Cross or Circle Pad, A, B, START, SELECT | the same |
| L or Y | L |
| R or X | R |

**The upper screen** shows the game at the size of the console it was made for, not the 240 x 160 cut of the GBA. **The lower screen** shows:

- the map of the dungeon you are in, with your way, when DUNGEON MAP is on in OPTIONS (I, II, III and IV; it is the same record that the map on the GBA shows),
- the party with level, HP and TP,
- buttons to touch: **DISPLAY** opens scaling (EXACT, 4:3, FULL or FIT), texture filtering (NEAREST, LINEAR or SHARP), scanlines (OFF, LIGHT or STRONG) and viewport settings (400×240, 320×240 or 256×192). FULL fills the selected viewport. The physical top LCD stays at 400×240. Tap BACK to return to the map and party. These settings are kept in `settings.txt`, **LIGHT OFF** darkens the lower screen until it is touched, **QUIT** saves and leaves. QUIT is there only in the
  lists: in a game SELECT, QUIT leads back to them.

Saves are written to a new file first, which then takes the place of the old one.

## Building

```
python3 source/portable/build_portable.py ROM.gba OUT --3ds --originals CARTRIDGES
```

It needs devkitARM with libctru (`DEVKITPRO`, `DEVKITARM`), or `PSC_3DS_TOOLKIT=FOLDER` after `tools/make_3ds_toolkit.sh FOLDER`, which makes the same parts from their sources on GitHub.

| File | What it does |
|---|---|
| `front/main_3ds.c` | screens, buttons, sound, files; the second processor draws |
| `front/second_screen.c` | the lower screen |
| `front/scale.c` | the sizes of the picture; the desktop version uses them, too |
| `front/rom_from_card.c` | reads the ROM in pieces, because 32 MB would be half of the memory of an old 3DS |
| `collection/live.c`, `../ingame/party.c` | what the lower screen shows, read from the memory of the running game |

## Speed

One picture takes 5 to 7 million instructions of the processor (I and Gaiden most, the text adventures 1 million). A New 3DS has about 13 million cycles for each, the first models 4.5 million. So a New 3DS should
be fast enough. **The first models (3DS, 3DS XL, 2DS) are expected to be too slow**: the program leaves pictures out when it is late, but that saves only about half of the work. This is an estimate.

## What was checked

- The same C files, compiled for a processor of the ARM kind as in the 3DS and run in qemu, give the same pictures and the same sound as the desktop version, bit by bit: 2,400 pictures each of I, II, IV, Adventure and a text adventure.
- With the ROM read in pieces and with pictures left out, all 14 games end in the same state.
- The lower screen was drawn on a PC from real saves of I to IV.
- Memory: about 31 MB of the 64 MB that an old 3DS gives to a program.
- `main_3ds.c` ran on a PC, with a stand-in for the console's own functions (`test/front_3ds_runs.c`) and the memory checks of the compiler: start, lists, games, touch, saves, settings, HOME, a slow console,
  one without the second processor, one without sound. That finds faults in this file, not a wrong use of the console.
- **Not checked in the original host tests:** anything on a real console or in an emulator of one. See the newer emulator notes below.

## The DS version on a 3DS

There is also a program for the DS, [NINTENDO_DS.md](NINTENDO_DS.md). It runs the GBA ROM directly and should be fast enough on every model, also on the first ones, through TWiLight Menu++. It shows the picture of the GBA. Nobody has tried it on a 3DS.

## Experimental embedded-ROM mode (2027-01-02)

The coroutine backend on 3DS uses native one-shot events; Windows, Linux and
RetroArch still use the existing pthread backend. This fixes hangs observed
when entering games and progressing through conversations in Azahar.

With your own matching local collection and original inputs, add
`--3ds-embed-rom` to the command above to package the collection into the
3DSX RomFS. Saves still live on the SD card. The frontend checks the embedded
ROM CRC and supports the original external-file mode when there is no embedded
ROM. Keep the generated executable and game data private.

The separate experimental build reached all 14 game selections, verified
eight text-adventure saves and cold restarts and exercised PSII conversations
and four dungeon floors using the existing debug warp. A single-file test also
reached PS1 naming in Azahar without an external collection.gba. These tests
used the plain-list diagnostic launcher. They do not qualify the newer display
frontend, sound, hardware or every game route as fully tested.
