#!/usr/bin/env python3
"""psc_art.py - puts a set of pictures into the art slots of the Phantasy Star Collection.

    python3 psc_art.py put  ROM.gba PICTURES OUT.gba     put every picture found in the folder into its slot
    python3 psc_art.py show ROM.gba OUTFOLDER            write what the slots of a ROM hold as PNG files, as the game shows them
    python3 psc_art.py list ROM.gba                      list the slots

Needs Python 3 and Pillow, nothing else.  Names, sizes and colour rules: docs/ART.md.
"""
import collections
import os
import struct
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from gbalz import lz77, unlz                              # noqa: E402  (the path has to be set first)

# ---- the slots ----

Slot = collections.namedtuple("Slot", "name width height use")      # width and height in tiles of 8 x 8 dots
SLOTS = [
    Slot("01_lab", 28, 14, "Rolf waits beside the tank"),
    Slot("02_still", 28, 14, "Nei in the tank, eyes closed"),
    Slot("03_awake", 28, 14, "she opens her eyes"),
    Slot("04_reunion", 28, 14, "the two meet again"),
    Slot("05_earthmen", 16, 24, "her page in the last battle of the ending"),
    Slot("06_talk", 28, 14, "optional: shown above the talks on the way"),
    Slot("07_together", 28, 14, "optional: the party steps in at Climatrol"),
    Slot("08_home", 28, 14, "optional: last picture of the revival"),
]

# ---- where the pictures are in the ROM (file offsets) ----

TABLE = 0xB90960                              # read by ingame/scene.c: magic, number of slots, one row per slot
MAGIC = b"PSCART1\0"
ROW = "<IIIIBBHHxx"                           # tiles, more tiles, map, palette, width, height, number of tiles, palettes
# Room for the pictures: old program code of PSIV that nothing reads.  Checked by writing over it: all maps, battles and
# scenes stay the same.
AREAS = [(0xB90A60, 0xB92600), (0xB47080, 0xB499C0), (0xB68BD0, 0xB6B2B0), (0xB6B310, 0xB6D310)]

# In a ROM with Script: Generations the end of the second room holds texts (ingame/link_generations.ld).
GENERATIONS, GENERATIONS_MAGIC = 0xB47500, b"PSCGEN1\0"


def areas(rom):
    if bytes(rom[GENERATIONS:GENERATIONS + 8]) != GENERATIONS_MAGIC:
        return AREAS
    return [(start, GENERATIONS if start < GENERATIONS < end else end) for start, end in AREAS]


# Tiles that can be loaded at once: the scenes use two free pieces of video memory, the first holds 294 tiles.
MOST_TILES, TILES_IN_FIRST_PIECE = 420, 294
MOST_PALETTES = 3

# ---- colours ----

# A Mega Drive has eight steps for each of red, green and blue.  The palettes of the collection show them like this:
GBA_STEPS = [0, 10, 15, 19, 23, 26, 28, 31]
MEGA_DRIVE_VALUES = (0, 36, 73, 109, 146, 182, 219, 255)      # the same steps in a picture with 8 bits per colour


def mega_drive_colour(rgb):
    return tuple(min(7, int(value * 7 / 255 + 0.5)) for value in rgb)


def gba_colour(steps):
    return GBA_STEPS[steps[0]] | GBA_STEPS[steps[1]] << 5 | GBA_STEPS[steps[2]] << 10


def exact_colour(rgb):
    """A colour of an indexed picture: Mega Drive colours follow the game's own steps, any other goes in as it is (5 bits)."""
    if all(min(abs(value - step) for step in MEGA_DRIVE_VALUES) <= 1 for value in rgb):
        return gba_colour(mega_drive_colour(rgb))
    red, green, blue = (min(31, int(value * 31 / 255 + 0.5)) for value in rgb)
    return red | green << 5 | blue << 10


def distance(a, b):
    """How different two Mega Drive colours look; the eye is best at green."""
    red, green, blue = (GBA_STEPS[x] - GBA_STEPS[y] for x, y in zip(a, b))
    return 3 * red * red + 6 * green * green + 2 * blue * blue


def reduce_colours(counts, limit=15):
    """At most this many colours: joins the pair that costs least until it fits.  counts: {colour: number of dots}."""
    counts = dict(counts)
    while len(counts) > limit:
        colours = list(counts)
        best = None
        for i, first in enumerate(colours):
            for second in colours[i + 1:]:
                # small but striking spots such as eyes keep their colour, therefore the power
                cost = min(counts[first], counts[second]) ** 0.4 * distance(first, second)
                if best is None or cost < best[0]:
                    best = (cost, first, second)
        _, keep, drop = best
        if counts[keep] < counts[drop]:
            keep, drop = drop, keep
        counts[keep] += counts.pop(drop)
    return list(counts)


# ---- from a picture to tiles: every tile is (palette number, 64 colour numbers) ----


def fit(image, width, height):
    """To this size in dots: a picture of the same shape is scaled, another one is cut in the middle first."""
    image = image.convert("RGB")
    if image.size == (width, height):
        return image
    scale = max(width / image.width, height / image.height)
    cut_width, cut_height = width / scale, height / scale
    left, top = (image.width - cut_width) / 2, (image.height - cut_height) / 2
    method = Image.BOX if scale <= 0.5 else Image.LANCZOS
    return image.resize((width, height), method, box=(left, top, left + cut_width, top + cut_height))


def tiles_of_indexed(image):
    """An indexed picture that keeps to one palette of 16 colours in each tile is taken as it is.  Otherwise None."""
    if image.mode != "P":
        return None
    dots, palette = image.tobytes(), image.getpalette()
    if max(dots) >= 16 * MOST_PALETTES:
        return None
    tiles = []
    for top in range(0, image.height, 8):
        for left in range(0, image.width, 8):
            tile = [dots[(top + y) * image.width + left + x] for y in range(8) for x in range(8)]
            used = {dot >> 4 for dot in tile}
            if len(used) > 1:
                return None
            tiles.append((used.pop(), [dot & 15 for dot in tile]))
    palettes = []
    for number in range(max(number for number, _ in tiles) + 1):
        colours = [palette[3 * i:3 * i + 3] or (0, 0, 0) for i in range(16 * number, 16 * number + 16)]
        palettes.append([0] + [exact_colour(rgb) for rgb in colours[1:]])     # colour 0 is always black
    return tiles, palettes


def tiles_of_rgb(image, palette_count):
    """Reduces the colours: every tile gets one of a few palettes, and the palettes are improved until nothing changes."""
    dots = image.load()
    tiles, counts = [], []
    for top in range(0, image.height, 8):
        for left in range(0, image.width, 8):
            tile = [mega_drive_colour(dots[left + x, top + y]) for y in range(8) for x in range(8)]
            tiles.append(tile)
            counts.append(dict(collections.Counter(tile)))
    whole = collections.Counter()
    for count in counts:
        whole.update(count)
    if len(whole) <= 15:
        palette_count = 1

    # to begin with: tiles sorted from blue and dark to red and bright, split in equal parts
    def warmth(count):
        return sum(n * (2 * GBA_STEPS[c[0]] - GBA_STEPS[c[2]] + GBA_STEPS[c[1]]) for c, n in count.items()) / 64

    order = sorted(range(len(tiles)), key=lambda i: warmth(counts[i]))
    group = [0] * len(tiles)
    for rank, i in enumerate(order):
        group[i] = rank * palette_count // len(tiles)

    palettes, nearest_known = [], {}

    def nearest(colour, number):
        """(distance, place in the palette) of the colour that comes closest"""
        if (colour, number) not in nearest_known:
            nearest_known[colour, number] = min((distance(colour, c), i) for i, c in enumerate(palettes[number]))
        return nearest_known[colour, number]

    def cost(i, number):
        return sum(n * nearest(colour, number)[0] for colour, n in counts[i].items())

    for _ in range(12):
        palettes = []
        for number in range(palette_count):
            together = {}
            for i, tile_group in enumerate(group):
                if tile_group == number:
                    for colour, n in counts[i].items():
                        together[colour] = together.get(colour, 0) + n
            palettes.append(sorted(reduce_colours(together or {(0, 0, 0): 1})))
        nearest_known.clear()
        better = [min(range(palette_count), key=lambda number, i=i: cost(i, number)) for i in range(len(tiles))]
        if better == group:
            break
        group = better

    result = [(number, [nearest(colour, number)[1] + 1 for colour in tile]) for tile, number in zip(tiles, group)]
    return result, [[0] + [gba_colour(c) for c in palette] + [0] * (15 - len(palette)) for palette in palettes]


# ---- packing ----

PARTS = ("tiles", "more", "map", "palette")


def tile_bytes(rows):
    """The GBA has two dots in a byte, the left one in the lower half."""
    return bytes(row[x] | row[x + 1] << 4 for row in rows for x in range(0, 8, 2))


def pack(image, width, height):
    """A picture as the game wants it.  Equal tiles are stored once, mirrored ones count as equal."""
    taken = tiles_of_indexed(image) if image.size == (8 * width, 8 * height) else None
    tiles, palettes = taken or tiles_of_rgb(fit(image, 8 * width, 8 * height), MOST_PALETTES)
    known, stored, cells = {}, [], []
    for number, dots in tiles:
        rows = [dots[8 * y:8 * y + 8] for y in range(8)]
        mirrored = [row[::-1] for row in rows]
        for flip, version in enumerate((rows, mirrored, rows[::-1], mirrored[::-1])):
            key = tile_bytes(version)
            if key in known:
                break
        else:
            key, flip = tile_bytes(rows), 0
            known[key] = len(stored)
            stored.append(key)
        cells.append(known[key] | flip << 10 | number << 12)
    first, more = stored[:TILES_IN_FIRST_PIECE], stored[TILES_IN_FIRST_PIECE:]
    return {
        "tiles": lz77(b"".join(first)),
        "more": lz77(b"".join(more)) if more else b"",
        "map": lz77(struct.pack(f"<{len(cells)}H", *cells)),
        "palette": b"".join(struct.pack("<16H", *palette) for palette in palettes),
        "tile count": len(stored),
        "palette count": len(palettes),
        "taken as it is": bool(taken),
    }


# ---- storing in the ROM ----


def find(folder, name):
    """The picture file of a slot, whatever its format."""
    for ending in (".png", ".PNG", ".bmp", ".gif", ".jpg", ".jpeg", ".webp"):
        path = os.path.join(folder, name + ending)
        if os.path.exists(path):
            return path
    return None


def put(rom, pictures):
    """Writes all slots anew.  rom: bytearray, pictures: {slot name: Pillow image}.  Returns the lines of a report."""
    # Plan the complete allocation before writing so an oversized or invalid
    # optional picture cannot erase the working set in the caller’s buffer.
    packed = {slot.name: pack(pictures[slot.name], slot.width, slot.height) for slot in SLOTS if slot.name in pictures}

    # the largest pieces first, each into the smallest room that is large enough
    free = [list(area) for area in areas(rom)]
    places = {}
    pieces = [(len(data[part]), name, part) for name, data in packed.items() for part in PARTS if data[part]]
    for size, name, part in sorted(pieces, reverse=True):
        room = next((r for r in sorted(free, key=lambda r: r[1] - r[0]) if r[1] - r[0] >= (size + 3 & ~3)), None)
        if room is None:
            raise SystemExit(f"The pictures are too large together: no room for {part} of {name} ({size} bytes). "
                             "Use fewer colours, larger plain areas or fewer slots.")
        places[name, part] = room[0]
        room[0] += size + 3 & ~3

    rows, report = [], []
    for slot in SLOTS:
        data = packed.get(slot.name)
        if not data:
            rows.append(bytes(struct.calcsize(ROW)))
            report.append(f"{slot.name:12} empty")
            continue
        if data["tile count"] > MOST_TILES:
            raise SystemExit(f"{slot.name} has {data['tile count']} different tiles, at most {MOST_TILES} are possible.")
        addresses = [0x08000000 + places[slot.name, part] if data[part] else 0 for part in PARTS]
        rows.append(struct.pack(ROW, *addresses, slot.width, slot.height, data["tile count"], data["palette count"]))
        size = sum(len(data[part]) for part in PARTS)
        report.append(f"{slot.name:12} {8 * slot.width:3}x{8 * slot.height:<3} {data['tile count']:3} tiles, "
                      f"palettes: {data['palette count']}, {size:5} bytes, "
                      f"{'colours taken as they are' if data['taken as it is'] else 'colours reduced'}")
    table = MAGIC + struct.pack("<I", len(SLOTS)) + b"".join(rows)
    if len(rom) < max(TABLE + len(table), *(end for _, end in AREAS)):
        raise ValueError("ROM is too short for the art storage regions")
    for start, end in areas(rom):
        rom[start:end] = bytes(end - start)
    for (name, part), address in places.items():
        piece = packed[name][part]
        rom[address:address + len(piece)] = piece
    rom[TABLE:TABLE + len(table)] = table
    report.append(f"{sum(end - start for start, end in free)} bytes free for pictures")
    return report


# ---- reading them back ----


def read_table(rom):
    if bytes(rom[TABLE:TABLE + 8]) != MAGIC:
        raise SystemExit(f"This ROM has no art slots (no PSCART1 table at {TABLE:X}h).")
    size = struct.calcsize(ROW)
    if struct.unpack_from("<I", rom, TABLE + 8)[0] != len(SLOTS):
        raise ValueError("Unexpected art slot count")
    return [struct.unpack_from(ROW, rom, TABLE + 12 + size * i) for i in range(len(SLOTS))]


def show(rom, row):
    """The picture of a slot as the game shows it, or None."""
    tiles, more, cells, palette, width, height, count, palettes = row
    if not count:
        return None

    def offset(address):
        return address & 0x1FFFFFF

    tile_data = unlz(rom[offset(tiles):]) + (unlz(rom[offset(more):]) if more else b"")
    cell_data = struct.unpack(f"<{width * height}H", unlz(rom[offset(cells):]))
    colours = struct.unpack_from(f"<{16 * palettes}H", rom, offset(palette))
    image = Image.new("RGB", (8 * width, 8 * height))
    dots = image.load()
    for i, cell in enumerate(cell_data):
        for y in range(8):
            for x in range(8):
                from_x, from_y = 7 - x if cell & 0x400 else x, 7 - y if cell & 0x800 else y
                two_dots = tile_data[32 * (cell & 1023) + 4 * from_y + from_x // 2]
                colour = colours[16 * (cell >> 12) + (two_dots >> 4 if from_x & 1 else two_dots & 15)]
                dots[8 * (i % width) + x, 8 * (i // width) + y] = tuple((colour >> s & 31) * 255 // 31 for s in (0, 5, 10))
    return image


# ---- the command line ----


def main(arguments):
    if len(arguments) < 2 or arguments[0] not in ("put", "show", "list"):
        raise SystemExit(__doc__)
    command, rom_path = arguments[:2]
    with open(rom_path, "rb") as rom_file:
        rom = bytearray(rom_file.read())
    rows = read_table(rom)

    if command == "put":
        folder, out_path = arguments[2:4]
        if os.path.abspath(rom_path) == os.path.abspath(out_path):
            raise SystemExit("Give the result another name than the ROM you start from.")
        pictures = {slot.name: Image.open(find(folder, slot.name)) for slot in SLOTS if find(folder, slot.name)}
        if not pictures:
            raise SystemExit(f"No picture found in {folder}. Names: {', '.join(slot.name + '.png' for slot in SLOTS)}")
        print("\n".join(put(rom, pictures)))
        with open(out_path, "wb") as rom_file:
            rom_file.write(rom)
        print("written:", out_path)
    elif command == "show":
        os.makedirs(arguments[2], exist_ok=True)
        for slot, row in zip(SLOTS, rows):
            image = show(rom, row)
            if image:
                path = os.path.join(arguments[2], slot.name + "_in_game.png")
                image.save(path)
                print("written:", path)
            else:
                print(slot.name, "empty")
    else:
        for slot, row in zip(SLOTS, rows):
            print(f"{slot.name:12} {8 * slot.width:3}x{8 * slot.height:<3} {'filled' if row[6] else 'empty ':6}  {slot.use}")


if __name__ == "__main__":
    main(sys.argv[1:])
