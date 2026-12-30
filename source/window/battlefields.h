/*
 * battlefields.h - which lines of the original's battlefields we show.
 *
 * A battlefield of the original has 192 lines, and 170 of them are to be seen above the status window: sky or ceiling, then
 * mountains or a wall, and from about line 100 on the ground, with the enemies' feet in line 120.  We have room for 128 lines
 * above our status window and 12 more beside it, and the enemies' feet are in line 78.
 *
 * To cut off the upper 42 lines would be easy, but the clouds, the mountain tops, the aurora of Rykros and the frame of the gate
 * are up there.  To squeeze the picture would lose lines everywhere.  So we show every battlefield from its first line on, at
 * full size, and leave out lines where the eye does not miss them: where a wall or the ground repeats itself.  The places were
 * searched by a program that compares every line with every other one (tools/explore/r15/groups.py, bgs.py), and looked at one by one.
 *
 * {first line, last line} from the top to the bottom, together 140 lines.
 */
enum { MOST_RANGES = 5 };
static const u8 SHOWN_LINES[32][MOST_RANGES][2] = {
    [0]  = {{0, 11}, {28, 93}, {106, 167}},             /* Motavia, desert: less sky */
    [1]  = {{0, 0}, {5, 46}, {64, 96}, {106, 169}},     /* beach: less sky between clouds and hills */
    [2]  = {{0, 71}, {104, 171}},                       /* grass */
    [3]  = {{0, 0}, {4, 57}, {72, 72}, {82, 82}, {85, 167}},    /* sea */
    [4]  = {{0, 69}, {103, 172}},                       /* Dezolis, two kinds of weather */
    [5]  = {{0, 69}, {103, 172}},
    [6]  = {{0, 44}, {73, 167}},                        /* machines, in seven colours */
    [7]  = {{0, 44}, {73, 167}},
    [8]  = {{0, 44}, {73, 167}},
    [9]  = {{0, 44}, {73, 167}},
    [10] = {{0, 44}, {73, 167}},
    [11] = {{0, 44}, {73, 167}},
    [12] = {{0, 44}, {73, 167}},
    [13] = {{0, 62}, {103, 179}},                       /* bricks */
    [14] = {{0, 70}, {99, 167}},                        /* stones */
    [15] = {{0, 70}, {110, 178}},                       /* roots */
    [16] = {{0, 22}, {62, 178}},                        /* red cave */
    [17] = {{0, 51}, {84, 171}},                        /* mine with wooden pillars */
    [18] = {{0, 70}, {110, 178}},                       /* roots, blue */
    [19] = {{0, 33}, {62, 167}},                        /* cave */
    [20] = {{0, 55}, {84, 167}},                        /* cave with columns */
    [21] = {{0, 77}, {112, 173}},                       /* Rykros: aurora, stars and hills */
    [22] = {{0, 32}, {63, 169}},                        /* gate: its pillars are shorter */
    [23] = {{0, 32}, {62, 168}},                        /* ice cave */
    [24] = {{0, 30}, {64, 172}},                        /* crystals, in three colours */
    [25] = {{0, 30}, {64, 172}},
    [26] = {{0, 30}, {64, 172}},
    [27] = {{26, 165}},                                 /* the last battle */
    [28] = {{0, 55}, {84, 167}},                        /* cave with columns, blue */
    [29] = {{0, 33}, {62, 167}},                        /* cave, green */
    [30] = {{0, 54}, {92, 176}},                        /* dead trees */
    [31] = {{0, 52}, {89, 175}},                        /* Zio's fortress */
};
