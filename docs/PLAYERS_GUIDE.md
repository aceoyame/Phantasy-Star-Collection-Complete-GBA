# What is in this build, for the player

All ROMs (Mainline, Stage26 and merged) have the same new parts. Old save files keep working.

## Buttons that are new or changed

| Game | Button | What happens |
|---|---|---|
| Phantasy Star I | the game's own menu, Options | a list: Options, Debug, New Game Plus, Dungeon Map, Script |
| Phantasy Star I | the game's own menu, **Talk** below Options | with Adapted or Generations: the party talks. Works in dungeons, too |
| Phantasy Star II | the game's own menu (B), **TALK** below EQP | with Adapted or Generations: the party talks. |
| I, II, III and IV | **L** in a dungeon | the map of where you have been. A row in each game's options turns it off |
| Phantasy Star I and II | **L** outside dungeons | the same as the row Talk |
| Phantasy Star II | START while walking | Options. With more to offer it becomes a list: OPTIONS, NEW GAME PLUS, DEBUG |
| Phantasy Star III | START while walking | the same |
| II, III and IV | SELECT anywhere (IV: not on its title) | pause window: CONTINUE, QUIT (back to the launcher) |
| II and III | START in battles, shops, conversations | the pause window as well |
| Phantasy Star IV | **START** while walking | SAVE, MESSAGE, BTL SPD, BUTTONS, DEBUG, OPTIONS (before on L). B closes it |
| Phantasy Star IV | **R** while walking | things, techniques, equipment (before on START). A and B are as before |
| Gaiden | START while walking | Options. With more to offer it becomes a list: Options, Debug, New Game Plus |
| Eight text adventures | START at the command list | SAVE GAME, LOAD GAME, DELETE SAVE, HOW TO PLAY |

"More to offer" means: the debug menu is open (in this test build always), or New Game Plus is possible right now.
All settings start at the values of the original games.

## New: larger pictures on the PC, versions for the Nintendo DS and 3DS

- **Windows and Linux:** F2 changes the size of the picture (whole steps, 4:3, full, as large as fits), F11 is full screen. Both are remembered. RetroArch has its own settings for that.
- **Nintendo 3DS:** a program for the Homebrew Launcher with the map of the dungeon and the party on the lower screen: [NINTENDO_3DS.md](NINTENDO_3DS.md). Nobody has tried it on a console yet.
- **Nintendo DS:** a program for flash cards, and for DSi and 3DS through TWiLight Menu++. It runs the GBA ROM from the card at its normal speed, with the map and the party on the lower screen: [NINTENDO_DS.md](NINTENDO_DS.md). Nobody has tried it on a console yet either.

## New: Dungeon Map

L in a dungeon shows every step you have taken there and where you are. II, III and IV: the directions move the picture, A goes back to you, B or L closes it. I: up and down move it. It is ON at first. The map remembers about 56 pieces of 16 x 16 steps for all four games together; when they are full, the oldest ones make room. More: [DUNGEON_MAP.md](DUNGEON_MAP.md).

## Script

I and II offer Adapted in a regular build and Generations when built with the disc pack. Both start on Original.

| Game | Set it here | What it brings |
|---|---|---|
| Phantasy Star I | Options, Script, Adapted or Generations | The party talks: press **L** on the map, or choose Talk in the game's own menu. New scenes when somebody joins and after great moments |
| Phantasy Star II | START, OPTIONS, SCRIPT, ADAPTED or GENERATIONS | The party talks: **L**, or TALK in the game's own menu (B). New scenes, longer briefings, and tasks for those who stay at home: they make things, train or rest |
| Phantasy Star III | START, OPTIONS, SCRIPT: IMPROVED | The whole story in a newer translation from the Japanese, by Excalibur_Z |

With the private pack, I and II speak the words of the English translations of Generation:1 and Generation:2: the story, the party, and the people in the towns, shops and houses. Many people say something else later in the story, or if you ask them again. Somebody who has no counterpart on the discs keeps the original line. There are small quests, too:

| Game | Quest | What to know |
|---|---|---|
| I | the Numeros family | begins by itself in a town of Palma; brothers and sisters in other towns, each pays a reward |
| I | Phil's book | THE BOTTLE begins it in Parolit once you have the axe, Sharissa in Camineet pays |
| II | Enos and Nanette | a ring and a letter between Zema's and Kueri's houses, with rewards on the way |
| II | Shelley | after the Control Tower |

The discs use the Japanese names: Eusis, Rudger, Anne, Huey, Amia, Keinz and Silka in II. Set NAMES to JAPANESE there and the menus say (almost) the same. In I the discs say Tyrone and La Shiec, the menus and battles keep Tylon and LaShiec.

Battles are not changed. It can be changed at any time. With ORIGINAL nothing is different. More: [SCRIPT_OPTION.md](SCRIPT_OPTION.md).

**Phantasy Star IV:** the merged ROM has fights at the size of the original, and in The Edge the calmer battlefield. Fights begin in white and the battlefield flashes at a critical hit, as on the Mega Drive; the way from map to map is black, as there.

## New in R17

- **Phantasy Star I:** dungeons run at full speed again, with FM and with PSG sound.
- **Phantasy Star IV, Stage26:** the picture no longer jumps when somebody begins to talk in a scene.
- **Phantasy Star IV:** SELECT opens CONTINUE / QUIT also during dialogue and scenes. DEBUG, TRAVEL, WARP asks for the region, the town or dungeon, and the room. DEBUG, MUSIC
  names every piece.
- **Windows and RetroArch:** the options MAP WARP and NAMES of IV work, the title and the lists look like those of the GBA, and SELECT (Backspace) opens CONTINUE / QUIT in every game.

## New in R16

- **Phantasy Star IV, shops and inns:** the keeper's face at full size; in shops his greeting, and a description of the thing under the cursor.
- **Phantasy Star IV, debug menu:** shorter, every row explains itself. PARTY builds the party: a member and a level for each of five places (abilities of the story come with the
  level), HEAL EVERYONE, and READY TEAMS, seven teams at level 60 for trying things out. The portable version has the same party builder.
- **Phantasy Star IV, sound and effects:** the vibrato of the music as in the original (heard most in the horns of "Ooze"); white dots that showed black and blocks of noise in
  some techniques and skills are gone.

## What looks different in R15

- **Phantasy Star I:** new letters, clear on the small screen (an 8 is an 8). On the map every line of the picture is shown, so nothing trembles when you walk up and down; you see 16 lines less at the top and at the bottom than before. Everywhere else the whole height is shown.
- **Phantasy Star IV, both ROMs:** story pictures and the faces of speakers at the size of the original, the map stays behind the story pictures, menus open in one step, no short gaps in the sound while walking or opening a menu.
- **Phantasy Star IV, Stage26 only:** battles at the size of the original, the last fight runs at full speed and without black places between the party.

## New Game Plus and the debug pages

- This is a test build: the debug menus of all games are always open. In a production build a debug menu opens when its game has been finished once, together with New Game Plus.
- Finish a game once and New Game Plus is offered at the first free moment of the next new game. "No" is fine: the offer stays in the menu for as long as the new game is untouched.
- In II, III and IV every row of OPTIONS and DEBUG explains itself at the bottom of the screen; I and Gaiden do it in their own windows. In IV, the fights of BATTLE use your party; PARTY and READY TEAMS change it, so do not save afterwards if you want to keep your own.
- COUNT AS FINISHED on a debug page sets the mark without playing through. Use it if you finished a game before this build.

What comes along in New Game Plus:

| Game | Kept | Left behind |
|---|---|---|
| I | levels, experience, equipment, everyday things, Meseta. Myau, Odin and Noah have theirs back when they join | story things. Perseus becomes a Ceram Shield |
| II | levels, equipment, bags, the baggage room of the Central Tower, Meseta | story things. The legendary set becomes the best shop goods |
| III | levels, equipment, Meseta. Later heroes start as strong as the old ones, whichever branch you marry into | story things |
| IV | levels, techniques and skills, equipment, Meseta, as each person joins | story things |
| Gaiden | levels, equipment, Meseta, as each person joins | story things. Legendary weapons become good shop weapons |

Phantasy Star Adventure and the eight text adventures have no levels to carry over and no fights to tune, so they have neither.

## Saving Nei (Phantasy Star II)

It is open in every game, from the first one on, with either script. Nothing has to be turned on.

1. Take Nei along. She speaks up by herself, without any button, a few steps after you arrive at a place. There are 19 talks: one in each of 13 places (Paseo, Mota, Arima, Shure, Oputa, Nido Tower, Zema, Kueri, Piata, Bio Lab, Roron, Uzo Island, Climatrol) and one with each of Rudo, Amy, Hugh, Anna, Kain and Shir in the party. There is one talk for each arrival; the next one comes when you go somewhere else. After each talk she says how many you have had and what she still wishes for, and she says it again at home when you put the party together: "Can Anna come along?"
2. In Climatrol answer **No** when Neifirst asks. With all 19 talks held, the others step in and the party fights Neifirst together.
3. Once the events after Climatrol are over and you are on your way again, the Clone Labs call you: she has opened her eyes. Go there, in Paseo.
4. She joins if there is a free place in the party. Otherwise pick her at home; the game asks whether she shall come along.
5. Her old claws and clothes do not fit any more. Shops in other towns sell better ones (Saber Claw, Thunder Crown, Laconian Vest, Wind Shoes). For the Animal Claw take Rudo and Nei to Oputa, and later to one of the two floors of Skure, with the hero wearing a Magic Cap. Both begin by themselves; the cat says what is missing.
6. The ending has a page of its own for her.

Without the talks, everything happens as in the original.
