# Save memory of the collection (32 KB, not expanded)

| Range | Owner |
|---|---|
| 0000-07FF | **new:** Dungeon Map: options and visited steps of I to IV, see [DUNGEON_MAP.md](DUNGEON_MAP.md). Byte 6: 1 = the DS program fills its upper screen. FFh in all older saves |
| 0800-0FFF | Phantasy Star II, two saves of 400h |
| 1000-1FFF | Phantasy Star III, two saves of 800h |
| 2000-3EFF | Phantasy Star IV, three saves of A00h from 2100 |
| 3F80-3F8C | options of IV |
| 3FA0-3FA5 | **new:** which games have been finished |
| 3FB0-3FB5 | **new:** the option Script of I, II and III |
| 3FC0-3FCC | options of II |
| 3FD0-3FDF | options of III |
| 4000-5FFB | Phantasy Star I |
| 6000-6FFF | Gaiden: three saves, **new:** 6E00-6F30 and 6FE0-6FE8 |
| 7000-73FF, 7F00-7F07 | original 128-byte chips of the text adventures |
| 7400-7EFF | adventure saves (R6), 11 blocks of 256 bytes |
| 7F10-7F14 | Gaiden: 47 47 53 56 01 = "the area 6000-6FFF is set up" |

Every game keeps to its own range. This was measured by watching all reads and writes, and tested by playing all games in one session.
**Nothing has to be converted.** Saves from every earlier build load, and older builds ignore the new places.

## Finished games, 3FA0

`'C' 'L' 'R' 1 bits bits^A5`. Bits: 1 = PSI, 2 = PSII, 4 = PSIII, 8 = PSIV, 10h = Gaiden, 20h = Phantasy Star Adventure (reserved).
Anything else reads as "none". The first letter is written last.

## The option Script, 3FB0

`'G' 'E' 'N' 1 bits bits^A5`. Bits: 1 = PSI Generations, 2 = PSII Generations, 4 = PSIII Improved. Anything else reads as "all original". The first letter is written last.

## Option records

| Record | Layout |
|---|---|
| II, 3FC0 | `P 2 O 2`, experience, meseta, enemies, cut, fixes, check, names, names^A5 |
| III, 3FD0 | `P 3 O 1`, experience, meseta, enemies, cut, fixes, warp, snow, tunnels, check, names, names^A5 |
| IV, 3F80 | `P 4 O 2`, fixes, experience, meseta, enemies (0 easy, 1 normal, 2 hard, 3 expert), cut, names, (free), warp, check |
| Gaiden, 6FE0 | `G G O 1`, money, experience, enemies, encounters, check |

Check byte for II, III and IV: k = 5Ah; for every byte before it k = (k*31 + byte) and FFh. Enemies of II and III are stored as 0 normal, 1 easy, 2 hard, 3 expert.
Gaiden defaults are 1, 1, 1, 5.

## The portable version

It uses the same save file. II can keep four games there and only two on the GBA: the other two are in a second file, `..._more.sav` (800h bytes). The size of its window is in `..._window.txt`; that file can be deleted. On the 3DS the files are `collection.sav`,
`collection_more.sav` and `settings.txt`.

## New bytes inside the games' own saves

These places are saved by the original games and were never used by them.

| Game | Work RAM | Meaning |
|---|---|---|
| I | C3C0 | 'N' = New Game Plus |
| | C3C1 | how often |
| | C3C2, C3C3 | enemy asked for by the tools, window waiting |
| | C3C4 + 6*person | level, experience (2), weapon, armour, shield to be handed over when this person joins |
| | C3E0-C3E7 | Script Generations: A7h, then one bit for each talk that was heard. Written only while the option is on |
| II | C7E0, C7E1 | 'N' = New Game Plus; how often |
| | C7E2-C7E4 | talks held with Nei, one bit each, 19 |
| | C7E5 | Nei: 0 as in the original, 1 the others step in, 2 in the Clone Labs, 3 about to wake, 4 alive |
| | C7E6 | 1 the present was given, 3 the swap was made |
| | C7E7, C7E8 | New Game Plus was offered; bit 0 the way was opened by the tools, bit 1 the new things exist, bit 4 the first values of the people are right (R12), 16 the Clone Labs have called |
| | C7E9 | how many of the three small talks after her return have been told |
| | C7F0-C7FC | Script Generations: A7h; one bit for each talk (7 bytes); task at home (1 make, 2 train, 3 rest); battles since then; the hero's experience at that moment (3 bytes). Written only while the option is on |
| III | C060, C061, C062 | 'N' = New Game Plus; how often; offered |
| | C063 | generation that has received its levels, plus 1 |
| | C064-C068 | levels of the hero, Mieu, Wren and the two others |
| IV | F4E4-F4E7 | 'N' = New Game Plus; how often; offered; window waiting |
| | F269 | CUT CONTENT: bits 0 to 2 = the thing in one of the three chests was taken (MAP, BLD-AXE, SPIRAL) |

Items that are new for Nei use item numbers that belong to things she can no longer wear (59h, 60h, 18h, 2Ch, 40h). When she comes back, other people's old things with these numbers are exchanged first, also in the baggage room (count C627h, things C628h-C63Fh).

Gaiden has no spare bytes in its 230-byte saves. Its New Game Plus data stands beside them: 6E00, 6E40, 6E80 (one per save: 49 bytes and a 4-byte sum at +56) and 6F00-6F30 (the running game). A save without such a copy is an ordinary save.

## Cartridge layout of the saves themselves

- **I:** save n (1-7) at 4000+400h*n is a copy of work RAM C300-C6FF; 4200+n = 1 marks it as used; 4210-4217 are the game's own options.
- **II:** save n at 0800+400h*n: C000-C1FF, then C700-C7FF, then C600-C6FF; every group of 8 bytes is reversed.
- **III:** save n at 1000+800h*n, every group of 8 bytes reversed; "PHANTASY STAR3" at +2, party size - 1 at +20h, work RAM C000 from +300h (people from +380h).
- **IV:** save n at 2100+A00h*n = work RAM from F100h; the header "PHANTASY STAR 4" stands at 2002.
- **Gaiden:** 6100, 61E6, 62CC, E6h bytes each = work RAM C4F7-C5DC.
- **Text adventures:** see `reference/SAVES_R6.md`.

## Dungeon exploration cache (experimental)

Version 1 uses a 16-byte header, then 14 records of 136 bytes. Magic DMP followed by byte 1; byte 4 is next eviction slot, byte 5 contains per-game disable bits. Record tag (game 1–4), map id low/high, chunk x/y, three reserved bytes, then 128-byte 32×32 visited-cell bitmap. Tags commit last. A region that is neither initialized nor all FF/all zero is never overwritten. Cache shares exploration across save slots and evicts old chunks in round-robin order. The original per-game saves remain unchanged. Disabled turns off collection and L shortcut; history is retained.
