"""small_tiles - tiles at three quarters of their size, for the nine enemies that are as wide as the screen of the original.

Of eight dots and eight lines six stay.  The plain way is to leave out the fourth and the last one everywhere; then eyes, teeth and
thin edges disappear where they happen to stand there.  Better: every quarter of a tile, 4 x 4 dots, becomes 3 x 3 dots by leaving out
one column and one line, and which ones is decided for each quarter alone.  All 16 possibilities are compared with the average colour of
what they stand for, and with how much light and dark there is in the whole quarter.
"""
import struct

# How much of each of four dots belongs to each of three.
SHARES = ((3, 1, 0, 0), (0, 2, 2, 0), (0, 0, 1, 3))
CONTRAST, OTHER_THAN_USUAL, HOLES = 0.3, 1500, 120000   # how much these things count; tried out by looking at the results


def colours(line):
    """16 colours of the GBA -> [(red, green, blue)] from 0 to 255"""
    return [tuple((colour >> part & 31) * 255 // 31 for part in (0, 5, 10)) for colour in struct.unpack("<16H", line)]


def dots_of(tile):
    """32 bytes, two dots in each, the left one in the upper half -> 8 lines of 8 numbers"""
    return [[tile[4 * y + x // 2] >> (0 if x & 1 else 4) & 15 for x in range(8)] for y in range(8)]


def packed(lines):
    """6 lines of 6 dots -> 32 bytes for small_cell() in battle_enemies.c: a word for each line, four bits for each dot, the left one in
    the lowest bits; bit 31 if there is no hole in the line."""
    words = [sum(dot << 4 * x for x, dot in enumerate(line)) | (0x80000000 if all(line) else 0) for line in lines]
    return struct.pack("<8I", *words, 0, 0)


def plain(tile):
    lines = dots_of(tile)
    return packed([[lines[y][x] for x in (0, 1, 2, 4, 5, 6)] for y in (0, 1, 2, 4, 5, 6)])


def smaller(tile, rgb):
    lines = dots_of(tile)
    result = [[0] * 6 for _ in range(6)]
    if any(tile):
        for y in (0, 4):
            for x in (0, 4):
                quarter = [lines[y + i][x:x + 4] for i in range(4)]
                for i, line in enumerate(best_choice(quarter, rgb)):
                    result[y // 4 * 3 + i][x // 4 * 3:x // 4 * 3 + 3] = line
    return packed(result)


def light(dots, rgb):
    values = [0.3 * rgb[dot][0] + 0.59 * rgb[dot][1] + 0.11 * rgb[dot][2] for dot in dots if dot]
    if not values:
        return None
    middle = sum(values) / len(values)
    return (sum((value - middle) ** 2 for value in values) / len(values)) ** 0.5, min(values), max(values)


def best_choice(quarter, rgb):
    if len({dot for line in quarter for dot in line}) == 1:
        return [line[:3] for line in quarter[:3]]
    # the average colour of what each of the 3 x 3 dots stands for, times 16, and how much of it is not a hole
    wanted = []
    for down in SHARES:
        for across in SHARES:
            total = [0, 0, 0, 0]
            for i, line in enumerate(quarter):
                for j, dot in enumerate(line):
                    share = down[i] * across[j]
                    if share and dot:
                        for part in range(3):
                            total[part] += share * rgb[dot][part]
                        total[3] += share
            wanted.append([value / 16 for value in total])
    whole = light([dot for line in quarter for dot in line], rgb)
    best = None
    for line_out in (3, 2, 1, 0):
        for column_out in (3, 2, 1, 0):
            choice = [[dot for j, dot in enumerate(line) if j != column_out] for i, line in enumerate(quarter) if i != line_out]
            dots = [dot for line in choice for dot in line]
            error = 0 if (line_out, column_out) == (3, 3) else OTHER_THAN_USUAL
            for dot, (red, green, blue, solid) in zip(dots, wanted):
                r, g, b = rgb[dot] if dot else (0, 0, 0)
                error += (r - red) ** 2 + (g - green) ** 2 + (b - blue) ** 2 + ((1 if dot else 0) - solid) ** 2 * HOLES
            left = light(dots, rgb)
            if left:
                error += CONTRAST * 9 * (2 * min(left[0] - whole[0], 0) ** 2 + (whole[2] - left[2] + left[1] - whole[1]) ** 2)
            else:
                error += CONTRAST * 9 * (2 * whole[0] ** 2 + (whole[2] - whole[1]) ** 2)
            if best is None or error < best[0]:
                best = (error, choice)
    return best[1]
