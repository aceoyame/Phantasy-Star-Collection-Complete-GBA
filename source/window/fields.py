"""fields - the battlefields of Phantasy Star IV as pictures: the small ones that the GBA version has, and those of Stage26.

The GBA version keeps 32 finished pictures of 240 x 160 dots: the battlefields of the original squeezed to three quarters across and
five sevenths down.  Stage26 throws them away and unpacks the battlefields of the original while a fight begins (battle_background.c).
This module makes the same picture as Stage26 while the ROM is built, and packs it in the form of the GBA version.  So a ROM whose
fights are those of Mainline can have the battlefields of Stage26 without a line of new code.

    small(rom, n)      the picture that the ROM has now: 160 lines of 240 colour numbers
    full_size(rom, n)  the picture of Stage26: battlefields.h says which 140 lines of the original it shows
    pack(pictures)     all 32 in the form of the ROM

How the GBA version packs: 32 words, for each picture its place; at that place 160 halfwords, for each line its place behind the
beginning of the picture; a line is a chain of "so many new dots" and "so many dots from so far back", as in LZ4, but only within
the line.  The game unpacks single lines, so no line may lean on another one.
"""
import os
import re
import struct

import numpy

from window.formats import enigma, kosinski, nemesis  # noqa: F401  (kosinski: battle_choice.py)

HERE = os.path.dirname(os.path.abspath(__file__))
PICTURES, END, COUNT, WIDTH, HEIGHT = 0x08BA815C, 0x08BF82C8, 32, 240, 160
IMAGE_END = 0x08BA815B                                  # the original's cartridge stands backwards, see original.h
RECORDS, RECORD_SIZE, ANIMATIONS = 0x6ED4, 12, 0x6E48   # battle_background.c: BACKGROUNDS, ANIMATIONS
MAP_COLUMNS, LEFT, LINES, COLOURS = 64, 40, 140, 13
STILL, WATER, LIGHTS, LAST_BATTLE = range(4)
WHITE_OF_THE_GAME = 14
THE_EDGE = 27                                           # the last dungeon.  The Profound Darkness has battlefields of its own


def original(rom, address, length):
    return rom.read(IMAGE_END - address - length + 1, length)[::-1]


def half(data, at):
    return data[at] << 8 | data[at + 1]


def long(data, at):
    return half(data, at) << 16 | half(data, at + 2)


# ---- the pictures that the ROM has ----

def unpack_line(data, at):
    line = bytearray()

    def length(count, at):
        if count == 15:
            while True:
                count, at = count + data[at], at + 1
                if data[at - 1] != 255:
                    break
        return count, at

    while len(line) < WIDTH:
        head, at = data[at], at + 1
        count, at = length(head >> 4, at)
        line += data[at:at + count]
        at += count
        if len(line) == WIDTH:
            break
        back, at = data[at], at + 1
        count, at = length(head & 15, at)
        for _ in range(count + 4):
            line.append(line[-back])
    if len(line) != WIDTH:
        raise ValueError("a line of a battlefield is too long")
    return bytes(line)


def small(rom, number):
    start = PICTURES + struct.unpack("<I", rom.read(PICTURES + 4 * number, 4))[0]
    data = rom.read(start, 0x10000)
    return [unpack_line(data, struct.unpack_from("<H", data, 2 * line)[0]) for line in range(HEIGHT)]


# ---- the pictures of Stage26 ----

def shown_lines():
    """battlefields.h: {number of the battlefield: the 140 lines of the original that are shown}"""
    with open(os.path.join(HERE, "battlefields.h"), encoding="utf-8") as header:
        return {int(number): [line for first, last in re.findall(r"\{(\d+), (\d+)\}", ranges) for line in range(int(first), int(last) + 1)]
                for number, ranges in re.findall(r"\[(\d+)\] += \{(.*)\},", header.read())}


def slot_of_first_colour(colours, changes):
    """Colour 1 is black in the GBA version; battle_background.c has the same routine and explains it."""
    if changes == LAST_BATTLE:
        return WHITE_OF_THE_GAME
    first = colours[0]
    if not first:
        return 1
    if first == 0x0EEE:
        return WHITE_OF_THE_GAME
    best, least = 2, None
    for i in range(2, COLOURS + 1):
        if (changes == WATER and 2 <= i <= 5) or (changes == LIGHTS and i >= 12):
            continue
        distance = sum(abs((first >> part & 15) - (colours[i - 1] >> part & 15)) for part in (0, 4, 8))
        if least is None or distance < least:
            best, least = i, distance
    return best


def full_size(rom, number, keep_first=False):
    """keep_first: colour 1 keeps its number, for a palette in which it need not be black"""
    record = original(rom, RECORDS + RECORD_SIZE * number, RECORD_SIZE)
    tiles_at, map_at, colours_at = (long(record, at) for at in (0, 4, 8))
    changes = original(rom, ANIMATIONS + number, 1)[0]
    packed = original(rom, colours_at, 2 * COLOURS)
    first = 1 if keep_first else slot_of_first_colour([half(packed, 2 * i) for i in range(COLOURS)], changes)
    tiles, cells = nemesis(original(rom, tiles_at, 0x8000), 0), enigma(original(rom, map_at, 0x2000), 0, 0)
    picture = []
    for y in shown_lines()[number]:
        line = bytearray()
        for column in range(LEFT // 8, (LEFT + WIDTH) // 8):
            cell = cells[(y >> 3) * MAP_COLUMNS + column]
            at = (cell & 0x7FF) * 32 + 4 * (7 - (y & 7) if cell & 0x1000 else y & 7)
            dots = [tiles[at + x // 2] >> (0 if x & 1 else 4) & 15 for x in range(8)]
            line += bytes(dots[::-1] if cell & 0x800 else dots)
        picture.append(bytes(first if dot == 1 else dot for dot in line))
    return picture + [bytes(WIDTH)] * (HEIGHT - LINES)


# ---- the colours of the GBA version ----

# It has one palette for all battlefields.  Colours that change stand behind the others: four of water or two of lamps.
SHARED_PALETTE, SHARED_COLOURS, WINDOW_COLOURS, FIRST_CHANGING = 0x08CD415C, range(1, 119), range(80, 85), 164
FIVE_BITS = 0x08872A90                                  # a table of the game: three bits of the original -> five of the GBA
BLACK = 1


def shared_numbers(rom, number):
    """[the number that each of the battlefield's 14 colours has in the GBA version].  Every colour of the original is in its palette."""
    record = original(rom, RECORDS + RECORD_SIZE * number, RECORD_SIZE)
    packed = original(rom, long(record, 8), 2 * COLOURS)
    colours = [half(packed, 2 * i) for i in range(COLOURS)]
    changes = original(rom, ANIMATIONS + number, 1)[0]
    if changes == LAST_BATTLE:                          # all of its colours are among those that change
        numbers = {i: FIRST_CHANGING + i - 1 for i in range(1, COLOURS + 1)}
    else:
        bits, palette = rom.read(FIVE_BITS, 8), struct.unpack("<256H", rom.read(SHARED_PALETTE, 512))
        numbers = {}
        for i, colour in enumerate(colours, 1):
            if changes == WATER and 2 <= i <= 5:
                numbers[i] = FIRST_CHANGING + i - 2
            elif changes == LIGHTS and i >= 12:
                numbers[i] = FIRST_CHANGING + i - 12
            else:
                wanted = sum(bits[colour >> 4 * part + 1 & 7] << 5 * part for part in range(3))
                numbers[i] = next(at for at in SHARED_COLOURS if palette[at] == wanted and at not in WINDOW_COLOURS)
    return [BLACK] + [numbers[i] for i in range(1, COLOURS + 1)]


def in_shared_colours(rom, number, picture):
    """A picture of Stage26 with the colour numbers of the GBA version."""
    numbers = shared_numbers(rom, number)
    table = bytes(numbers) + bytes([BLACK]) * (256 - len(numbers))
    return [line.translate(table) for line in picture]


# ---- packing ----

def pack_line(line):
    """The shortest chain, found from the end of the line to its beginning."""
    def extra(count):
        return 0 if count < 15 else 1 + (count - 15) // 255

    dots = numpy.frombuffer(line, numpy.uint8)
    same, best = numpy.zeros(WIDTH, int), [(0, 0)] * (WIDTH + 1)        # best: for each place the longest match, and how far back
    for at in range(WIDTH - 1, 0, -1):                  # same[d]: how many dots from here on are those that stand d + 1 before them
        same[:at] = (same[:at] + 1) * (dots[at] == dots[at - 1::-1][:at])
        back = int(same[:at].argmax())
        best[at] = (int(same[back]), back + 1)
    # cost[i]: bytes for the dots from i on, if a new chain link begins there; choice: (new dots, dots of the match, how far back)
    cost, choice = [0] * (WIDTH + 1), [None] * (WIDTH + 1)
    for i in range(WIDTH - 1, -1, -1):
        cost[i], choice[i] = 1 + extra(WIDTH - i) + WIDTH - i, (WIDTH - i, 0, 0)
        for new in range(WIDTH - i):
            if new + 3 >= cost[i]:
                break                                   # more new dots cannot be shorter than what is known
            match, back = best[i + new]
            if match < 4:
                continue
            for use in {match, min(match, 18), *range(4, min(match, 8))}:
                price = 1 + extra(new) + new + 1 + extra(use - 4) + cost[i + new + use]
                if price < cost[i]:
                    cost[i], choice[i] = price, (new, use, back)
    result, i = bytearray(), 0

    def more(count):
        rest = count - 15
        while rest >= 255:
            result.append(255)
            rest -= 255
        result.append(rest)

    while i < WIDTH:
        new, use, back = choice[i]
        result.append(min(new, 15) << 4 | (min(use - 4, 15) if use else 0))
        if new >= 15:
            more(new)
        result += line[i:i + new]
        i += new + use
        if use:
            result.append(back)
            if use - 4 >= 15:
                more(use - 4)
    return bytes(result)


def pack(pictures):
    """[32 pictures] -> the whole block.  Pictures and lines that are the same are kept once."""
    offsets, block, known, packed_lines = [], bytearray(), {}, {}
    for picture in pictures:
        key = b"".join(picture)
        if key not in known:
            table, body, places = [], bytearray(), {}
            for line in picture:
                if line not in places:
                    if line not in packed_lines:
                        packed_lines[line] = pack_line(line)
                    places[line] = 2 * HEIGHT + len(body)
                    body += packed_lines[line]
                table.append(places[line])
            while len(block) % 4:
                block.append(0)
            known[key] = 4 * COUNT + len(block)
            block += struct.pack(f"<{HEIGHT}H", *table) + body
        offsets.append(known[key])
    return struct.pack(f"<{COUNT}I", *offsets) + bytes(block)


def replace(rom, full, wanted=range(COUNT)):
    """Packs all battlefields again, those with the numbers in `full` as Stage26 shows them.  Nobody needs those that are not wanted: they
    become black.  Returns the room that is left behind them."""
    pictures = [[bytes([BLACK]) * WIDTH] * HEIGHT if number not in wanted else
                in_shared_colours(rom, number, full_size(rom, number, keep_first=True)) if number in full else small(rom, number) for number in range(COUNT)]
    block = pack(pictures)
    block += bytes(-len(block) % 32)
    if PICTURES + len(block) > END:
        raise ValueError("the battlefields do not fit")
    rom.replace(PICTURES, rom.read(PICTURES, END - PICTURES), block + bytes(END - PICTURES - len(block)))
    if [small(rom, number) for number in range(COUNT)] != pictures:
        raise ValueError("the battlefields are not what they should be")
    return PICTURES + len(block), END
