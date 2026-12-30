# How the ROM is put together

GBA address = place in the ROM file + 08000000h. Addresses are hexadecimal.

## The parts and how each one runs

| Part | How it runs | Source |
|---|---|---|
| Launcher, pause window | machine code of the original GBA collection | none; changes in `source/` |
| Phantasy Star I | Z80 program (cartridge image at 082D3B80, 512 KB, SMS Power retranslation 2.6.1), **interpreted** by the 8-bit engine PSC8 on Mainline, native code inside that engine on Stage26 ([parts/NATIVE8.md](parts/NATIVE8.md)) | image; changes as Z80 source in `ingame/ps1_*.asm` |
| Gaiden | Z80 program (image at 09EF2D50, 256 KB used), like I | image; changes in `gaiden/` |
| Phantasy Star Adventure | Z80 program (image at 08353B80), like I | image |
| PSC8, the 8-bit engine | interpreter in ARM assembler, video, sound, saves | `upstream/psc-int-dec17/Release48/source/psc8`, nearly the state in the ROM. Missing: `fm_steady.s`, `fast_opll.c`, `fast_opll_block.c`, `core/gen_asm.py` |
| Phantasy Star II and III | 68000 programs that the makers of the GBA collection turned into ARM and Thumb code | none; changes in `repairs/` and `ingame/` |
| Phantasy Star IV | ARM and Thumb port | parts in `upstream/`; changes in `repairs/` and `ingame/` |
| Eight text adventures | 68000 programs translated to native code, a few routines interpreted | translator and runtime in `upstream/`; changes in `adventures/` |
| Everything in `source/` | C with small ARM and Z80 parts | complete |

I, Gaiden, Phantasy Star Adventure and the text adventures also exist as portable C for other computers: [parts/PORTABLE.md](parts/PORTABLE.md).

## Where new code and data are

| Range | What | Who watches the limits |
|---|---|---|
| 08045A50-08045C00 | hooks of II and III that need a near place | `ingame/link.ld` |
| 0920E160-0920F780 | save menu of the adventures (two rooms) | `adventures/saves.py` |
| 0920F780-09210400 | picture building and sound restart | `adventures/continuity.py` |
| 09210400-09210A40 | FM engine: tables | `adventures/fm_engine.py` |
| 09210A40-09211100 | pacing, loading loops | `adventures/speed.py` |
| 09211100-09211530 | save menu, third room | `adventures/saves.py` |
| 09213700-09218B00 | FM engine: feedback waves | `adventures/fm_engine.py` |
| **09208000-09209000** | **must stay zero:** it is played as silence | `adventures/silence.py` |
| Mainline: 091A10CC-091A3000; Stage26: 08BCC520-08BF5FDC | code of `window/` | `window/__init__.py`, `apply()` |
| 09270200-09271438 | Phantasy Star I: its original letters (for the portable version) and the code of `psi_screen/` | `psi_screen/__init__.py` |
| 09EF1AB0 | IV: sound blocks at the right moment (`repairs/psiv_sound_blocks.s`) | `repairs/psiv.py` |
| Stage26: 08BACCFC-08BC969A | free, 117 KB (were the small battlefields); meant for the films of techniques | `window/__init__.py` |
| Stage26: 091A10CC-09202A34, 0922B000-0924CE40; Mainline: five places | native 8-bit games | `native8/__init__.py`, `ROOMS` |
| 102 pieces of IV's old image | the same; the list is `native8/dead_code.txt` | `native8/__init__.py` |
| 08B81160-08B8F95F | all menus (`ingame/`), about 300 bytes free; behind them to 08B90158 the shop of IV (`window/`). Some small rooms of `native8/dead_code_small.txt` lie at the end: the build leaves out those that the menus reach (`small_rooms()`) | `ingame/link.ld`, `link_generations.ld` |
| 08B2F270-08B2FB54, 08B54CB8-08B55370 | Dungeon Map | `MAP_ROOMS` in `ingame/install.py` |
| 08B47500, 08B5EB94, 08B2E47C, 08B5BF10, 08B9E84C, 08B49A60 | Script: Generations; without it, 08B5EB94 holds the menu of I | `GENERATIONS_ROOMS`, `PLAIN_ROOMS` there |
| what is left of all rooms | texts of Script: Generations that do not fit above, and what the people in the towns say; about 5,500 bytes free in `proportional` | `place_far_texts()`, `place_people()` there |
| behind the packed battlefields to 08BF82C8; with bosses as in Stage26 also 091A10CC-091A3400 | room for these texts: the battlefields need less than in the base ROM, and `window/` tells what it leaves (`rom.free_rooms`) | `window/__init__.py`, `fields.py` |
| 08B90960-08B92600 and three more | pictures of Nei's story, 10,076 bytes free | `art/psc_art.py` |
| 08B92600-08B94600 | lists of places and music of IV | `ingame/link.ld`, `ps4_travel.c` |
| Mainline: 08B94600-08B96600; Stage26: 08BE0000-08BF5FC0 | more room for the native 8-bit games | `native8/__init__.py`, `ROOMS` |

Between 08A815C and 08BA815C lies the old cartridge image of IV, which nothing executes. Parts of it hold the menus and pictures. **Some places in it look free and are not:** 08B330C0-08B35F80 (scene 97 reads it), 08B72160-08B77958 (enemies 82 and 98), 08B4B75C-08B4F15C (bosses), 08B3A15C-08B3E15C (addresses that native code loads).

A place counts as free only after this test: overwrite it, run all maps, enemies, bosses and scenes, compare. Zeros prove nothing: in Gaiden the first zero after the text "Patch (C)CTC/Magic" is its end mark.

## Work memory

| Range | Use |
|---|---|
| 02036000, 02038500, 02039E00 | windows of II and III: the picture under them, text |
| 0203C000-0203C8FF | II: item and shop tables of the running game |
| 0203CA00-0203CBFF | one text in II's own letters |
| 0203D3E8-0203D40F | small state of the menus |
| 0203DF00 | variables of `ingame/` (not while IV runs) |
| 0203D920-0203DE20 | window layer of II and III while a menu is open (`ingame/ui_layer.c`); neither game uses it, tried with a pattern in it. 0203D940-0203DABF: while an answer of Script: Generations is unpacked in II |
| 0203D500-0203DD20 | state of the native 8-bit games (`native8/runtime.c`) |
| 0203D280-0203D2D1 | I: two lines of the picture while the menu with the row Talk is laid out, and whether it is on the screen (`LINES_KEPT` in `ingame/hooks_generations.s`) |
| 0203F618-0203F6E3 | I: where each line of the picture is (`psi_screen/lines.c`); the engine's two tables of lines are at 0203F100 and 0203F700 |
| 02036000-0203B000, 0203B000-0203EC00 | IV, Stage26: a fight (`window/battle.h`) |
| 0203D040-0203DEFF | otherwise free while the 8-bit engine runs; Gaiden's page at 0203D100-0203D2FF, and in I the same place while an answer of Script: Generations is unpacked. The stack is much too short for that |
| 03000014, 03003C60, 03004AF4, 03005D80 | FM engine while an adventure runs (rooms in `adventures/fm_engine.py`) |

| 0203C000-0203C5FF | III: the text of SCRIPT: IMPROVED that is being told (`ingame/ps3_improved.c`) |

I, inside the memory of its Z80: DEA0-DED1 belong to our menus and scripts (`ps1_menu.c`, `gen_ps1.c`; from DEBD on `ps1_window.asm`, the line of the picture under the row Talk); the game uses nothing from DE80 to DEDD.

## The option Script

`ingame/generations.h` is the way in. [SCRIPT_OPTION.md](SCRIPT_OPTION.md) has the files and the rooms in the ROM.

## The 8-bit engine (I, Gaiden, Phantasy Star Adventure)

Read `README.md` and `z80a.h` in its folder first.

| What | Where |
|---|---|
| start of the image, mask for the banks | 03007734 |
| processor: page table, registers, state | 030040D0 (offsets in `z80a.h`) |
| write to a bank register or save memory | 086D98AC |
| bank number to address | 086CFE88 (replaced by `ingame/hooks_8bit.s`) |
| work RAM C000-DFFF | 02015ADC |
| video RAM and its copy | 02000004, 0201C898 |
| banks 0 and 1 run from copies in work memory | 02004004, 02008004 |

`LD A,R` answered with the time that was left. That is why Gaiden never had a random battle in the older builds; it gets real random numbers now (`repairs/gaiden_random.s`).

## Phantasy Star II and III

- The original data stands backwards in the ROM: Mega Drive address a = GBA 08477BD7 - a in II, 08134A57 - a in III. So 16 and 32 bit numbers can be read directly.
- Work RAM of the 68000 also stands backwards: address a = GBA 0200FFFF - (a and FFFFh). `G8()` and `G16()` in `ingame/hw.h` do this.
- The collection has the data in another order than the original cartridges, so addresses in a disassembly of the original do not fit. Examples: II 12D68h there is 2276h here, III 38772h there is 3B794h here.
- Variables with names: `ingame/ps2.h`, `ingame/ps3.h`.

## Phantasy Star IV

- Work RAM = 02000000 + offset, bytes in the order of the Mega Drive.
- START menu 0885BE14, scene dispatcher 0880B1C4 (every scene passes 0880B1CC; 8021h is the ending), field loop copied from 09EEC0B0 into fast memory.
- Pictures of windows are built at 0202A000 (240 x 160, one byte per dot).
- Variables with names: `ingame/ps4.h`.

## Save memory

[SAVE_FORMATS.md](SAVE_FORMATS.md) says what every range belongs to.
