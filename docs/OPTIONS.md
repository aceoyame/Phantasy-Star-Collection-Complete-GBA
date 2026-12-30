# Options ledger: all 33 settings

PASS = the effect was seen in the running game, in both lanes unless noted. PARTIAL = works, part of it not exercised. Emulators only (VBA-M core and mGBA 0.10.5); no physical GBA and no Delta run was possible here.

Records in cartridge RAM: Script 3FB0 (I, II and III together), PSII 3FC0, PSIII 3FD0, PSIV 3F80, Gaiden 6FE0. A damaged or missing record gives the original values.

## Phantasy Star I (the game's menu, Options): new

| Setting | Values | Checked | Result |
|---|---|---|---|
| Script | Original, Generations | all 75 entries of the pack, page by page, in VBA-M, mGBA and the desktop version; Original leaves the save bytes as they were | PASS |
| Dungeon Map | ON, OFF | see below | PASS |

## Phantasy Star II (START, OPTIONS)

| Setting | Values | Checked | Result |
|---|---|---|---|
| BUG FIXES | OFF, ON | GIRES and SHINB; Laconian Dagger 45/7 instead of 4/22; hit chance no longer overflows; escape with a zero rate (6,584 cases) | PASS |
| EXPERIENCE | x1 to x4 | 185 / 370 / 555 / 740 in a real fight, paid once; cap 9,999,999 | PASS |
| MESETA | x1 to x4 | 713 per fight times 1 to 4, paid once | PASS |
| ENEMIES | EASY, NORMAL, HARD, EXPERT | HP 50/100/150/200 %, attack and defence 75/100/125/150 %; 645 checks | PASS |
| CUT CONTENT | OFF, ON | two Aukba items, RYUFE, Central Tower scene, Kueri and Ustvestia lines, VANLEADR formation. Tyler's explanation was decoded, not reached in play | PARTIAL |
| NAMES | ENGLISH, JAPANESE | Eusis, Rudger, Anne, Huey (Amia, Kinds, Shilka) | PASS |
| SCRIPT | ORIGINAL, GENERATIONS | all 117 talks, scenes, quests and events of the pack and the tasks at home, in VBA-M, mGBA and the desktop version | PASS |
| DUNGEON MAP | ON, OFF | see below | PASS |

## Phantasy Star III (START, OPTIONS)

| Setting | Values | Checked | Result |
|---|---|---|---|
| BUG FIXES | OFF, ON | last level of all 17 growth tables; random battles on Dahlia; battle fallback and generation clean-up as routines only | PARTIAL |
| EXPERIENCE | x1 to x4 | paid once; share capped at 65,535, total at 99,999,999 | PASS |
| MESETA | x1 to x4 | paid once | PASS |
| ENEMIES | EASY, NORMAL, HARD, EXPERT | HP 50/100/150/200 % (HP only, as designed) | PASS |
| CUT CONTENT | OFF, ON | eight empty shop places filled. Royal Ribbon, Ceramic Bandana and two shops were never restored | PARTIAL |
| MAP WARP | OFF, ON | Escapipe works anywhere once a return point exists | PASS |
| SNOW GEM | OFF, ON | shop 23, 5,000 Meseta, refused without money or room; used at the 10/12 tunnel | PASS |
| TUNNELS | OFF, ON | 13 entrances, 12 complete walks, random battles in all six tunnels, save and cold start | PASS |
| NAMES | ENGLISH, JAPANESE | 763 texts, menus, battles. R25 verifies compact Marlena, Searren and Shiin in portraits and the shop SELL list. Temple list replays remain to be qualified | PARTIAL |
| SCRIPT | ORIGINAL, IMPROVED | 534 of 542 texts told by a man in a village with English names, every fifth with Japanese ones; 61 places with random input; all four endings watched. Eight texts cannot be told that way: four with a name or number that the game puts in, four that he does not tell in the original either | PASS |

## Phantasy Star IV (START, OPTIONS)

DUNGEON MAP stands beside GAME OPTIONS, which has the rows below (desktop version: one list).

| Setting | Values | Checked | Result |
|---|---|---|---|
| FIXES | OFF, ON | Vision; cures that cure nothing; shield elements (8,694 hand pairs); PSYCO-WAND not for Raja; Elsydeon statistics; Wren level 91; levels of absent members (948 level steps) | PASS |
| EXP | x1 to x4 | 5/10/16/21 each from the same fight; message shows the paid amount; cap 9,999,999 | PASS |
| MESETA | x1 to x4 | 6/12/18/24; cap 9,999,999 | PASS |
| ENEMIES | EASY, NORMAL, HARD, EXPERT | HP x0.5/1/1.5/2, other values x0.75/1/1.25/1.5; 459 cases | PASS |
| CUT | OFF, ON | three chests that the original leaves empty: MAP, BLD-AXE, SPIRAL; once each, kept through save, sale and switching | PASS |
| MAP WARP | OFF, ON | RYUKA and Telepipe choose on the map: all 23 places, 70 random sets of visited towns, cancel costs nothing | PASS |
| NAMES | ENGLISH, JAPANESE | all 37 dialogue banks, menus, battle, level-up | PASS |

## Phantasy Star Gaiden (START, Options): new

| Setting | Values | Checked | Result |
|---|---|---|---|
| Money | x0.5, x1, x2, x3, x4 | 19 real battles per lane over all values, 0 wrong; paid once | PASS |
| Experience | x0.5, x1, x2, x3, x4 | the same battles, 0 wrong; paid once | PASS |
| Enemies | Easy, Original, Hard, Very Hard | about 610 damage values through the game's own attack code, 0 wrong. Won fights in the first area, of 60: 34 / 31 / 26 / 22. First boss at level 10: 7 / 8 / 4 / 1 of 10 | PASS |
| Encounters | Off, 12.5%, 25%, 50%, 75%, 100%, 150%, 200% | see below | PASS |

Encounters per 1,000 steps inside the collection, battle start replaced by a counter (3,000 steps per value outdoors):

| Setting | Off | 12.5% | 25% | 50% | 75% | 100% | 150% | 200% |
|---|---|---|---|---|---|---|---|---|
| expected from the game's own rate | 0 | 14.6 | 29.3 | 58.6 | 87.9 | 117.2 | 175.8 | 234.4 |
| Mainline, pacing | 0 | 12.3 | 35.0 | 60.0 | 83.7 | 123.3 | 170.0 | 248.3 |
| Mainline, walking on | 0 | 13.3 | 28.7 | 59.0 | 88.3 | 116.3 | 173.0 | 234.0 |
| Stage26, uneven steps | 0 | 11.3 | 31.0 | 58.7 | 88.3 | 122.0 | 184.0 | 235.3 |
| dungeon, both lanes (700 checks per value) | 0 | 11.4 | 31.4 | 52.9 | 108.6 | 117.1 | 177.1 | 230.0 |

**Gaiden had no random battles at all in every earlier build of the collection.** The game asks the processor's refresh register for its random number and the 8-bit engine answered with a value that never fell below the limit. This build gives it a real random source, always, whatever the setting.

## Dungeon Map (I, II, III and IV)

ON at first. Walked with the buttons through one dungeon of each game: every step that was walked is in the save memory and in the picture, none that was not. Another floor is another map. OFF: nothing is noted, L does nothing. The setting of one game leaves the others alone and survives a cold start. VBA-M, mGBA and the desktop version.

## How the settings persist

Tested for all four games: closing the window, returning to the launcher, switching between games, cold start with old and new save files, new games, damaged records (36 damaged, blank, wrong version, out of list for Gaiden). Records are written only when a value changes, first letter last, so an interrupted write leaves no valid record.
