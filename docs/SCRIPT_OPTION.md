# The option Script

An option inside Phantasy Star I, II and III. It is ORIGINAL at first; then the games play as before. It can be changed at any time and does not touch a save.

| Game | Where | Values |
|---|---|---|
| I | the game's menu, Options, row Script | Original, Generations |
| II | START, OPTIONS, SCRIPT | ORIGINAL, GENERATIONS |
| III | START, OPTIONS, SCRIPT | ORIGINAL, IMPROVED |

## Generations

I and II include the mapped English dialogue from Generation:1 and Generation:2. The script tables live in `source/ingame`. You don't need the discs to build or play.

| | I | II |
|---|---|---|
| talks, scenes, quests, hints | 75 | 92 |
| events in front of the game's own texts | - | 25 |
| lines of the game that are replaced | - | 1105, 1810 |
| people in the towns, shopkeepers | 156 texts of the game, 410 answers | 183 texts, 376 answers |
| slots left empty | none | TEXT 1107: the event RECORDER BACK plays there instead |

- **Quests, I:** the Numeros family (TRES, UNO, DOS, TRES THANKS, SEIS, NUEVE, SIETE, OCHO, CINCO; 11,000 Meseta in all), Phil's book (THE BOTTLE, SHARISSA; 5,000 Meseta).
- **Quests, II:** Enos and Nanette, Shelley. Two rewards of the disc do not exist in this game: Enos gives a Trimate instead of the berries, the Motavian a Moon Dew instead of the Motavian Ring.
- **People in the towns:** they say what their counterparts on the discs say, and it changes with the story: before and after the great events, with this or that companion, with a thing in the bag, after the end of La Shiec. Somebody who is asked again says the next thing that fits. In II the shops, doctors, Clone Labs, Data Memory and teleport stations have the greetings of their town.
- **Not taken over:** everything about battles. A person keeps the original line where the discs have nobody like him, or where his line carries a hint, a price or a question that this game needs: for example the Laconian Pot of Nekise, the passport office, the way to GasClear (the disc sells gas masks elsewhere), the cake seller of Roron. Four signs that neither game can write are replaced: `*` by `-`, `;` by `,`, `é` by `e`, and quotation marks in I by the game's own.
- A place starts only when its conditions are given (part of the story, town, party, things in the bag, what was heard before). They are in the pack and in `tools/build_generation_pack.py`; those of the people in the towns in `tools/generation_people.py`.
- L or Talk with nothing new to say: both say so.

The [editable source](../source/ingame/dialogue/) and [table instructions](VERBATIM_SCRIPT_PACK.md) are included for anyone changing the dialogue.

## Nei's way belongs to the base game

Her 19 talks, the fight together, the Clone Labs, her new things and her page in the ending are there with every script, and from the first game on. No New Game Plus and no debug tool is needed.

## Improved, Phantasy Star III

All 542 texts of the story that the retranslation covers have new words. The names follow the option NAMES. The endings are included.

## Where the words come from

| Script | Source | Permission |
|---|---|---|
| Generations I and II | English translations of Generation:1 and Generation:2 | Credits and rights remain with the original creators and translators. |
| Improved III | ExcalZ/ps3-retranslation, https://github.com/ExcalZ/ps3-retranslation | MIT, `source/ingame/LICENSE-ps3-retranslation` must stay with it. Only words were taken, none of its changes to the program. People, places and things have the names of this collection; endings were shortened to the room on the screen, and one text (305FE) keeps the American words |

The other known retranslation of III (Peaches and Rebecca Capowski, 1.2) was not used, because no licence was found for it.

The words of the discs stay as their translators wrote them, names too. II's option NAMES, JAPANESE brings its menus closer to them; I has no such option, so its menus say Tylon where the script says Tyrone.

## Not included

These parts of the remakes are changes of the games themselves, not of story or events: strength levels of attacks, timed defence, charged specials, combinations of gems, redesigned dungeons, the map item.

## For programmers

- Built by default. `build.py --no-generations` leaves the option out. (It no longer makes R26 byte for byte: the Dungeon Map and Nei's open way are in every build.)
- The option is six bytes in the save memory at 3FB0, see SAVE_FORMATS.md. `source/ingame/generations.h` is the way in.
- See [updating the tables](VERBATIM_SCRIPT_PACK.md) for changes to dialogue or conditions. `tools/import_ps3_retranslation.py` makes `ps3_improved.txt` from a copy of the retranslation.
- The texts are packed: a byte from 80h on stands for two others. III's text is unpacked to 0203C000-0203C5FF when the game begins to tell it.
- The people in the towns: `gen_words()` in `generations.c` chooses the answer, `ps1_hooks.asm` and `gen_ps1.c` feed it to I's own text window letter by letter, `ps2_nei.c` writes it in II's codes. These texts have a dictionary of 2,400 pairs and codes of 12 bits (`pack_people()`), which takes half of the room of plain text. `tests/test_people.py` hears every answer.
- Talk in the games' own menus. II: `ps2_window()` and `ps2_menu_waits()` in `start.c` give the menu window a sixth row, with a copy of its text and its size; it is there with Script: Generations only (`more_row()`). I: `ps1_window.asm` draws a seventh row, `write_menu_rows()` and `talk_from_menu()` in `ps1_menu.c` fill it; the collection spreads the rows of this menu over the screen with a routine that knows six rows only, so `lay_out_longer_menu()` in `install.py` makes a copy of it for seven.
- Desktop version: the same C files for I and II. For III `source/portable/ps3_texts.py` writes the finished texts behind the game's own data.
- Rooms in the ROM, all in places of the old PSIV cartridge image that nothing reads: `GENERATIONS_ROOMS` and `MAP_ROOMS` in `ingame/install.py`. Texts that do not fit there go into what is left of all other rooms (`place_far_texts()`); the byte 1Fh inside a text leads to the next piece.
