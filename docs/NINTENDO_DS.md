# The collection on the Nintendo DS

A program for a flash card (DS, DS Lite) or the SD card of a DSi or 3DS with TWiLight Menu++ or a similar menu. It runs the ROM of the collection itself: the DS has a processor of the same family as the GBA.
The ROM stays on the card and is read in pieces of 4 KB, as the GBA reads its cartridge.

**Nobody has run this on a console yet.** It runs in an emulator that was made stricter for this purpose. What was checked is written at the end.

## Playing

On the card:

```
phantasy_star.nds                      the program, anywhere
phantasy_star/collection.gba           the ROM, 32 MB, either edition
phantasy_star/collection.sav           your save, the same file as on the GBA; can be left out
```

Buttons are those of the GBA. X and Y do nothing.

**The upper screen** shows the game. **LARGE** on the lower screen uses the near-full-screen renderer (254 x 183 pixels) and **SHARP** goes back to the exact 240 x 160. The DS LCD is 256 x 192 (4:3). LARGE uses the existing near-full-screen affine display path, with a narrow border to keep its two alternating rendering paths aligned. The choice is kept.

**The lower screen** shows

- the map of the dungeon you are in with your way, when DUNGEON MAP is on in OPTIONS (I, II, III and IV; the same record as the map on the GBA). Touch it to see the party, **MAP** brings it back;
- the party with level, HP and TP; below the map in short, otherwise in full;
- **LIGHT OFF**: the lower screen stays dark until it is touched. With the console closed both screens are dark; the game goes on.

Saves are written about a sixth of a second after the game has saved. The way through a dungeon is written at the latest five seconds after a step. Do not switch off right after saving.
Keep a copy of a save that you care about.

If something is missing, the program says so on the screen: no card, no ROM, a ROM that is not complete, a ROM in too many pieces on the card.

## How it works

The base is [GBARunner3](https://github.com/Gericom/GBARunner3) by Gericom. It lets the game run directly on the processor and steps in where the game touches something that a DS does not have. The program shows its name at the start.

What had to be added for the collection (`source/nds/collection/`):

| File | What it does |
|---|---|
| `arm9/Translator.c` | GBARunner3 keeps a small game's code in memory. The collection has code all over 32 MB, of which one game uses about 70 to 190 KB. Each piece of code is translated once, when the game first gets there, into a place where it stays; jumps go from one translated piece to the next |
| `arm9/Bios.c`, `BiosAsm.s` | the few functions of a GBA's own ROM that the games call. No file from a GBA is needed |
| `arm9/BitmapMode.c` | the battles of IV use the bitmap mode of the GBA, whose lines are 240 bytes long; those of a DS are 256. Two backgrounds, moved line by line, show the memory as it is |
| `arm9/MixerPatches.cpp` | the music mixers of II and III change their own instructions. A DS has an instruction cache and would go on with the old ones |
| `arm9/LowerScreen9.cpp`, `arm7/LowerScreen.c` | the second processor draws the lower screen while the first one plays the game; the size of the picture |

Changes to GBARunner3 itself are in `source/nds/changes.txt`: pairs of timers count correctly (the text adventures ran twice as fast), only changed parts of the save are written, messages.

Memory (4 MB): 256 KB for the game, 640 KB program, 128 KB lower screen, 512 KB translated code, 2.5 MB pieces of the ROM.

## Building

```
source/nds/build.sh [FOLDER]
```

on Linux (or WSL). At its top it says which packages it needs. It fetches GBARunner3, libtwl, libnds and three small tools in fixed versions from GitHub, and makes `phantasy_star.nds`. It does not need the ROM.
`source/nds/collect.sh` takes changed files back into `source/nds`.

**GBARunner3 has no licence file.** That means that its author has not allowed others to pass it on. So its code is not in this project, only the changes to it are, and **the finished `phantasy_star.nds` is for your own use**.
Ask Gericom before you publish it.

## What was checked

`tests/nds/run.py` runs the DS program in the core of melonDS. That core was made stricter (`tests/nds/melonds.patch`): it keeps the contents of the processor's caches and gives outdated ones to the program, as a real console does.

- All six games and text adventure 1 start from the menu and play; the frame counters of the games go as fast as on the GBA. II and III keep the processor about 60 % busy.
- No outdated instruction in any of them. Two real faults were found that way and by the counters: the mixers of II and III, and the double speed of the text adventures.
- The map on the lower screen shows exactly the recorded steps in I to IV. LARGE shows the same dots in every picture, so it does not flicker.
- Saving in IV: the save is on the card 12 pictures later and goes on after switching off.
- Music of I, II and IV has the same spectrum as on the GBA (correlation 0.994 to 1.000). Nobody has listened.
- From the tests of the collection: menus of I and Gaiden, dungeon map of I, New Game Plus of II and III, quests of II, Nei's way in II (130 checks), changing between games. The rest was not run on the DS program.
- The translator knows every instruction that seven games ran in long plays with random buttons (`tests/nds/translator_runs.c`).

**Not checked:** anything on a real console: speed of real cards, sound by ear, the pen on a real screen, the DSi and 3DS, sleep and other menus than the emulator's direct start.

## Building from cached sources

If you already have the eight matching source archives, set `PSC_NDS_ARCHIVES` to their absolute directory before running the build. Use GitHub tar archives named REPOSITORY-VERSION.tar.gz, with repository names as in the clone URLs and versions as listed in `source/nds/versions`. Start with a fresh work directory when you change versions. Without this setting the builder fetches the pinned versions with Git.

## PSIV dungeon crash in R26

During the Tonoe basement walk the ARM9 fetched ten old instructions starting at 0x03007850 after IV reused the same stack area for different code. Execution jumped to 0xE55EC000 and the translator stopped. The DS build now leaves the instruction cache off for GBA IWRAM. The translated ROM and EWRAM keep their existing cache settings. This can affect speed. Check battles and sound on a console.

Use a fresh work directory for this update. The builder checks the runner patch inputs and will tell you if a local work directory predates this fix. Your save is separate.

The focused regression needs the matching arm9.elf next to the .nds, the PSIV level 1 save under tests/saves, [melonDS](https://github.com/melonDS-emu/melonDS) with the included test patch, [dosfstools](https://packages.debian.org/trixie/dosfstools) and [mtools](https://packages.debian.org/trixie/mtools). It checks the map, switches to the party and back, and checks for stale instructions.

    bash source/nds/build.sh work/ds
    bash tests/nds/build.sh
    python3 tests/nds/run.py work/ds/phantasy_star.nds collection.gba --iv-map

## Experimental standalone cartridge mode (2027-01-02)

The original external-file/flash-card build above remains available unchanged.
The separately tested single-file candidate reads an embedded guest from its
DS cartridge image and uses the cartridge EEPROM rather than a DLDI save file.
For that experimental bootstrap, use a **fresh** work directory:

```sh
PSC_NDS_STANDALONE=1 bash source/nds/build.sh work/nds-standalone
```

Install `patch` in addition to the original build dependencies. The standalone
overrides contain the recovered translator and BIOS fixes, explicit guest
memory transfers, ARM7 startup/linker corrections, display capture and
cartridge save support. They retain the tested diagnostic VRAM-store counter.
Do not collect these overrides back into the ordinary DLDI source.

The bootstrapped test image must retain the supplied parent cartridge's
identity, capacity and used length for the emulator to identify the save
device. The exact-image assembler in `source/nds/standalone/assemble_test_candidate.py`
requires both the verified local standalone parent and the matching bootstrap.
It refuses any mismatching input and preserves everything outside the header,
bootstrap and single guest opcode fix. It is not a general packager for other
GBA builds or editions.

Both GBA editions use the corrected shared scene backup source; the tested
standalone guest also contains that fix. The portable platforms draw scenes
into a separate canvas and do not use the affected GBA backup area.

QA: PS1 map rendering was compared against mGBA, PS1 and all eight text
adventures passed save/cold-reload in melonDS, and PSIII reached the field and
responded to movement in a 16,440-frame replay. The earlier melonDS 0.9.5
launch test was repeated with the fixed PS1 renderer. These are experimental
results; real hardware, the actual iOS Delta app and full game completion
remain unverified. The exact-image assembler does not distribute any ROMs.
