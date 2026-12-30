# The deep pass of 29 December 2026

After the first candidate (production CRC F729DE62) the games were played by programs for some hours and the code was read again. This is what came out. Everything ran in emulators; nothing here was seen on a GBA.

## Found and repaired

| Game | What happened | Cause | Test |
|---|---|---|---|
| IV | After a lost fight, START on the title stopped the game with a red screen | a second new game in one session went through a check that only the first one passes. Older than this work | `psiv_title` |
| IV | White pictures on the way to another map (13 to 60 frames) and at the end of each menu (5) | the screen was switched off, and a GBA that is switched off is white. The original is black there, and so it is now | `psiv_black_screens` |
| IV | A fight began with a black screen and one white picture | the original goes white: the map becomes brighter for 13 frames, the screen stays white, and the battlefield comes out of it. This is back, for all fights, also those that begin in a menu | `psiv_black_screens` |
| IV | A critical hit did not make the battlefield flash in fights that the GBA version draws | the original flashes white up to three times; the GBA version had taken this out. It is back (`window/critical.c`) | `psiv_black_screens` |
| I, II, Generations | People in the towns kept their original lines with the option on | they speak the discs' lines now, see SCRIPT_OPTION.md | `people` |
| build | The last small rooms for III's texts were inside the room of the menu code. Nothing had been damaged yet, but the next larger menu would have been | the build leaves out what the menus use | the build stops |
| IV | After Nazan and other attacks that dim the screen, the status window could show wrong numbers, and a hit could get lost | ours: the window's code kept r9 where the game wants r10 back | `psiv_colour_fade` |
| II, Generations | The scene of a story event came again when the same text was shown again | now once in a session | `generations_2` |
| II, Generations | Companions with 0 HP took part in talks and hints; Nei talked with 0 HP | they are left out, and she "cannot talk now" | `psii_nei` |
| II, Generations | After Nei's progress came "Nobody has anything new" as well; her small talk hid all hints | one message; small talk and hints take turns | `psii_nei` |
| I, Generations | In New Game Plus the scenes about the mantle, the axe and the bottle came at the very beginning, because these things are kept | they wait for their part of the story | `generations_pack` |
| II, townspeople | The list of what they say could begin at an odd place in the ROM; the GBA cannot read it there. Some people then gave no answer. It depended on the length of the other texts | it always begins at a word, and the build checks that | `people` |
| I, Talk in the menu | With two or more in the party a black strip stayed on the screen under the window that asks who | all lines are drawn again | `menu_rows` |
| Desktop | A key that was pressed and released within one frame was lost | it counts for one frame | none |

## Played

| What | How much |
|---|---|
| Random play in all six games, option Script on and off, from many places | about 4.5 million pictures, two emulators |
| Every reachable step, from states that branch out | II 101 maps, III 74, IV 76; 47,000 steps |
| Fights of IV, 300 commands each | all 153 enemies and the 40 of the boss list with the first team, a part of them with six other teams, and once more all of them in the preset `merged-experiment` |
| II with Nei in every state, full bags, fallen members, with and without New Game Plus | 87 starts |
| The whole test kit with random bytes in the memory at power-on | passes |

Three new detectors watched this: functions that lose registers, memory that two parts of the program use, and the accesses that were watched before (`tests/deep/`). They found the third line above; no ordinary test had seen it.

## White and black in IV, compared with the original

The original program was run in the desktop version, which has the video chip of the Mega Drive, and measured picture by picture beside the GBA version.

| Moment | Original | GBA version now |
|---|---|---|
| ordinary fight, boss, fight from a menu | 13 pictures brighter, white for 45 to 66, battlefield out of white | 13 brighter, white for 6 to 13 (it loads faster), battlefield out of white |
| critical hit | three white flashes of the battlefield, the windows stay | the same; with many enemies one flash can be left out, because the game leaves out pictures |
| fight over | fades to black | black |
| another map, stairs, doors | black | black |
| inn | fades to black and back | the same |
| menus, shops, the message of a chest, some talks in events | no interruption | 5 to 9 black pictures when they close, because the GBA draws the map again (these were white in all earlier versions) |

**Events:** all 150 events that the debug menu can start were run in the GBA version and in the original (1,800 pictures each, nine of them 6,500 in the original), with a picture taken at every step. Wherever the GBA version turns white, the original does, too: 29 events, nearly all of them the beginning of a fight. No event was found where only the original is white.

**The black pictures when a window closes** cannot be hidden by leaving the last page on the screen. That was tried: the layers of the map need all of the picture memory in which such a page could wait, and one sees garbage instead.

II and III were compared the same way. Both fade to white before a fight in the original and in the GBA version; II stays white for 43 pictures (original 25), III for 140 (original 51), because the GBA loads longer. The new parts change nothing there.

## Seen, and left as it is

- IV: after a lost fight a routine of the sound asks a register of the GBA that cannot be read, and so a transfer goes on that it wants to stop. Nothing comes of it.
- II: some code of the original GBA collection writes to a place in the ROM. Nothing happens.
- IV, debug menu: `L R PAGE` in the list of enemies means LEFT and RIGHT. The shoulder buttons are A there and begin the fight.
- IV: a few more places could stop the game with a screen of one colour if a map had an exit of an unknown kind. No map has one that was met here.
