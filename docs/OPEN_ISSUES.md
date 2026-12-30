# What is open, 29 December 2026

## Must be done by a person before 1.0 is tagged

| What | Why it is open |
|---|---|
| A real GBA and a GBA Micro | No hardware here. Look at: IV's story pictures and menus (HW-01, timing), long fights, saving in every game |
| Delta on the iPhone | Not run |
| Windows itself | The program was built and started under Wine only: title, launcher, first menus of I and II, size of the picture and full screen |
| Nintendo 3DS | The program was built and never started. [NINTENDO_3DS.md](NINTENDO_3DS.md) says what was checked without a console; the first models are probably too slow |
| Nintendo DS | The program runs in a strict emulator and was never on a console. [NINTENDO_DS.md](NINTENDO_DS.md). It contains GBARunner3, which has no licence: not to be published without its author |
| Dungeon Map and the quests in a longer play | One dungeon of each game was walked, with the change to a second floor; quests were started at their places, not reached by playing |
| Listening | No sound was judged by ear. The sound code did not change in this work |
| One longer play of II and III with the option Script on | All talks, texts and endings were started one by one, not reached by playing |

## Findings of the audits

"Closed" means: the source was read again and, where it says so, a test ran on this source.

| ID | State |
|---|---|
| GBA-01 second revival changes gear | Closed. Fixture passes |
| GBA-02 failed adventure save loses the old one | Closed. 48 fault cases pass |
| GBA-03 damaged adventure record | Closed. 532 damaged records refused without a change in memory |
| GBA-04 Gaiden checksum | Closed. Fixture under UBSan |
| GBA-05 options and New Game Plus records | Closed. Fixtures for all three record versions and both games |
| PC-01 malformed save file on the desktop | Closed. Fixture passes, `source/` and `desktop_overlay/` are the same |
| PC-02 old pause picture after a restored state | Closed. Fixture passes |
| PC-03 second copy of a cartridge save | Closed. Fixture passes |
| PC-04 wrong ROM on the desktop | Closed. Size, layout and CRC32 of the ROM are checked |
| DBG-01 debug reset of II | Closed. It works before Climatrol only and keeps things and New Game Plus data |
| AUDIT-01, AUDIT-05 story background colours | Closed. The module was rewritten; sprite colours are never dimmed |
| AUDIT-02, 07, 09, 10 debug tools, help texts | Closed. The waking tool closes and opens its window; the checks change nothing |
| AUDIT-03, AUDIT-06 the others vanish while somebody casts | As in the original. Not a defect |
| AUDIT-04 room for the menus | Closed. 1,767 bytes are free with GCC 14.2 |
| AUDIT-08 test of Nei's points | Closed. The kit's own test was brought up to R26 |
| IV-01 who is shown when an enemy attacks | Closed in emulators. 36 long fights in two cores, about 130 members fell, some to attacks on everybody: nobody was away longer than one attack |
| IV-03 red screen after a lost fight; IV-04 white screens on the way to a map; IV-05 wrong numbers after Nazan | Closed, see DEEP_PASS.md |
| IV-02 story pictures in natural order | Partly. The opening was played in both cores; later scenes were not |
| HW-01 interrupts while a page is shown | Open, needs hardware. Unchanged since R23 |
| HW-02 stack | Closed in emulators. II and III: the deepest call seen ended at 03003D0C, their data end at 03003C50. IV: the program's stack begins at 03007F80, that of the interrupts at 03007280 and reaches down to 03006DE0, 224 bytes above the data. While the program mixes sound it uses the same stretch (down to 03006EA0) with interrupts allowed. So interrupts write into it, about twice a frame; but what they write over is never read again: none in more than 600,000 pictures and 26 long fights, looked at byte by byte |
| PKG-01 from the cartridges to the base pair | Open. `build.py` begins with the two R2 base ROMs. The older chain from R237 is in the repository (docs/R238_BUILD_CHAIN.md) |
| Gaiden: two saves with the same contents | Open, rare. New Game Plus data could go to the wrong one of two identical saves |
| III-01, NEI-01, IV-20 and older entries | As in the register of R26; nothing new is known |

## Known limits of the new parts

- **Dungeon Map:** 56 records for all four games and all saves together; the oldest make room. In I it is a list of letters, six rows at a time. IV draws a new page in about 8 frames, therefore the picture moves in larger steps there.
- **Script: Generations, II:** TEXT 1107 has no words of its own, the event RECORDER BACK plays there. Two rewards are stand-ins, see SCRIPT_OPTION.md.
- **Script: Generations, both:** some people keep their original lines, see SCRIPT_OPTION.md, "Not taken over".
- **Script: Generations, I:** town names in the conditions were found by their place on the map, because the game does not store them as text.
- **Source packages:** `source/art/pictures` (five pictures of Nei's story) must be there. Without them the build works and the pictures are silently missing; that was so in the handoff of 28 December.
- **Script:** what the remakes changed in the games themselves is not included, see SCRIPT_OPTION.md.
- **IV, windows:** when a menu, a shop or the message of a chest closes, the screen is black for 5 to 9 pictures (0.1 seconds). The original has no such blink; see DEEP_PASS.md.
- **Battles:** ordinary enemies and the party must have the same size; full-size enemies need full-size bosses.
- **The first frames of II:** townspeople walk one step differently than in R26, because the games of chance begin one picture later.
