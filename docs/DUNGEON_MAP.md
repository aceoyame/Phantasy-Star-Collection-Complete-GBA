# The option Dungeon Map

L in a dungeon of Phantasy Star I, II, III or IV shows where the party has been and where it is. It is ON at first; the row DUNGEON MAP in the options of each game turns it off for that game.

| Game | Row | The picture |
|---|---|---|
| I | the game's menu, Options | letters: `X` = you, `o` = visited; 16 x 6 squares at a time, up and down move it |
| II, III | START, OPTIONS, last row | squares of 4 x 4 dots, one for each step; the party blinks |
| IV | START, OPTIONS, DUNGEON MAP | the same, in the colours of IV's windows; the party is yellow |

II, III and IV: the directions move the picture, A goes back to the party, B, L or START closes it. Nothing is shown that was not visited.

## What counts as a dungeon

`dungeon_map_is_dungeon()`:

- **I:** the game is in its dungeon part (C202 = 0Bh).
- **II:** all maps but the open land, the towns and the sea.
- **III:** maps with random battles that are not under the sky, and the two palaces without battles that are built like dungeons (120, 186).
- **IV:** the dungeons and towers of `gen_ps4_places.py`, by map number.

Elsewhere L does what it did: the talk with Script: Generations in I and II, nothing in III. In IV L does nothing outside.

## IV: the buttons

| Button while walking | What opens |
|---|---|
| START | SAVE, MESSAGE, BTL SPD, BUTTONS, DEBUG, OPTIONS (was on L from R15 on) |
| R | things, techniques, equipment (was on START) |
| L | the map, in a dungeon |

START and R are the same with the map turned off. In a vehicle all buttons do what they did. The World Map is not touched.

## Save memory 0000-07FF

16 bytes: `D M P 2`, the record that is replaced next, one bit for each game whose map is off (1 = I ... 8 = IV), a byte of the DS program. Then 56 records of 36 bytes: game and map, column and row of a square of 16 x 16 steps, 32 bytes with one bit for each step. When all are in use the oldest record of another map makes room. The first letter of the header and the first byte of a record are written last.

The first version (`D M P 1`, the handoff of 28 December) is converted: its options stay, its records do not. A region with anything else in it is never written; then the map shows only the party. The records belong to the cartridge, not to one save: all saves of a game share them.
