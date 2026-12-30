"""battle - the battles of Phantasy Star IV at the size of the original: where the game's code has to call ours, and all the
places in it that know the smaller picture it had before.  battle.h explains the picture, docs/parts/PS4_WINDOW.md what was measured."""
import os
import re
import struct
import subprocess
import tempfile

from rompatch import arm_branch, words
from window import small_tiles
from window.formats import nemesis

HERE = os.path.dirname(os.path.abspath(__file__))
PLACES = ("battle_places.txt", "battle_effects.txt")
WIDE = (*range(130, 136), 139, 140, 152)                # is_wide() in battle.c
DARK_FORCE, ZIO, COLOURS_OF_ZIO = 130, (139, 140, 152), 0x343CA
FLOOR, MIXED_FLOOR = 78, 85                             # the enemies' lower edge in our picture: FLOOR_LINE in battle.h


def apply(rom, address):
    replace_routines(rom, address)
    replace_places(rom, address)
    restore_tiles(rom)
    enlarge_enemies(rom)


def arm_jump(address):
    return words(0xE51FF004, address)                   # LDR PC,[PC,#-4]


def thumb_jump(address):
    return bytes.fromhex("004b1847") + words(address | 1)       # LDR R3,[PC] / BX R3


def replace_routines(rom, address):
    """The game's own routines for a line of the background, an enemy, a member of the party and so on."""
    # numbers that hold the address of a routine
    rom.replace(0x0883D068, words(0x08AD82B4), words(address["background_copy_entry"]))
    rom.replace(0x088306B8, words(0x088284FC), words(address["battle_colours_entry"]))
    rom.replace(0x0880405C, words(0x08CB71C8), words(address["enemy_area"] | 1))
    # the first instructions of a routine
    rom.replace(0x087F2C3C, words(0xE3510086, 0x13510087), arm_jump(address["draw_enemy_entry"]))
    rom.replace(0x088057D8, words(0xE3560001, 0xBA000006), arm_jump(address["enemy_columns_entry"]))
    rom.replace(0x08844854, words(0xE92D4FF0, 0xE28DB01C), arm_jump(address["hit_tick_entry"]))
    rom.replace(0x08835400, bytes.fromhex("80b500af98290bd8"), thumb_jump(address["enemy_colours"]))
    rom.replace(0x0884C334, bytes.fromhex("f0b503af95b00b90"), thumb_jump(address["redraw_enemies"]))
    rom.replace(0x08C491FC, bytes.fromhex("f0b503af95b00b90"), thumb_jump(address["redraw_party"]))
    rom.replace(0x0883D09C, bytes.fromhex("f0b503af8bb00d00"), thumb_jump(address["draw_party_member"]))
    rom.replace(0x0883D304, bytes.fromhex("f0b503af93b00e90"), thumb_jump(address["status_window"]))
    rom.replace(0x087FBD8C, bytes.fromhex("b0b502af094a8918"), thumb_jump(address["save_behind"]))
    rom.replace(0x087FBDBC, bytes.fromhex("b0b502af094a8918"), thumb_jump(address["restore_behind"]))
    rom.replace(0x0883B138, bytes.fromhex("7847fde704f01fe5"), thumb_jump(address["draw_swing"]))
    rom.replace(0x088F8248, words(0xE59F30E4, 0xE5930000), arm_jump(address["picture_entry"]))
    rom.replace(0x088F6D00, words(0xE92D4DF0, 0xE28DB018), arm_jump(address["fade_entry"]))
    # the game's own way to show the last battle, its changes of form and its end: never begins.  Two times BCC becomes B
    rom.replace(0x08830298, words(0x3A00005C), words(0xEA00005C))
    rom.replace(0x08804384, words(0x3A000008), words(0xEA000008))
    rom.replace(0x0884CC6C, words(0x08045C24), words(address["change_form_entry"]))
    rom.replace(0x08839B84, words(0xEB11D778, 0xE1A00000), arm_jump(address["wide_death_entry"]))
    # what it painted over Zio's picture until his face appears: PUSH becomes BX LR
    rom.replace(0x0888E33C, words(0xE92D4FF0), words(0xE12FFF1E))
    rom.replace(0x08830E04, words(0x08045C00), words(address["take_shape_entry"]))
    # inside of one: LDR R4 and LDR R5, the two addresses of the enemies' colours
    rom.replace(0x088F82B8, words(0xE59F4088, 0xE59F5088), arm_jump(address["glow_entry"]))
    # hide offscreen battle effect sprites before 9-bit OAM X wrap (slasher triple-pass fix)
    rom.replace(0x08844610, words(0xE3A020FF), arm_branch(0x08844610, address["clip_arm_effect_x"]))


# ---- the enemies' sizes ----
# The game keeps four numbers for every enemy, which it showed smaller: where its table of lines is, width, height, first line.  Now
# width, height and first line are those of our picture; the table of lines is not needed any more, and its place tells battle_enemies.c
# how many columns and lines at the edges of the picture are always empty, and whether the first tile is.

ENEMIES, ENEMY_BOXES, ENEMY_ART = 153, 0x08D5A994, 0x08CD435C
MOVING_TILES, STILL_TILES, ENEMY_MAPS, ENEMY_COLOURS = 0x08CD567C, 0x08D1D95C, 0x08D3EA3C, 0x08D4523C
MOVING_PARTS = 0x10FCE                                  # the original's list of what moves
IMAGE_END = 0x08BA815B                                  # the original's cartridge stands backwards, see original.h


def enlarge_enemies(rom, kinds=range(ENEMIES)):
    """kinds: in a mixed ROM only some of them, mixed.py; there the floor is that of the GBA version"""
    floor = FLOOR if len(kinds) == ENEMIES else MIXED_FLOOR
    for kind in sorted(kinds):
        old = rom.read(ENEMY_BOXES + 16 * kind, 16)
        art = struct.unpack("<8I", rom.read(ENEMY_ART + 32 * kind, 32))
        if not any(old[4:12]):
            continue
        first_is_empty = art[3] > 0 and not any(rom.read(STILL_TILES + art[2], 32))
        if kind in WIDE:
            new = struct.pack("<4B3I", 0, 0, 0, first_is_empty, art[6] * 6, art[7] * 6, 0)
        else:
            width, height = art[6] * 8, art[7] * 8
            new = struct.pack("<4B3I", *empty_edges(rom, kind, art), first_is_empty, width, height, max(0, floor - height))
        rom.replace(ENEMY_BOXES + 16 * kind, old, new)


TILE_LISTS = 0x27F3AE                                   # the original's list of what belongs to an enemy, 20 bytes for each


def restore_tiles(rom, kinds=range(ENEMIES)):
    """The GBA version had changed all tiles of the enemies: they were blurred, so that nothing thin fell on the dots that its smaller
    picture left out.  Now they are those of the original again, in the same number and order; those of the wide enemies are made
    smaller in a better way (small_tiles.py).  Only for the first Dark Force the plain way is better: it keeps his teeth."""
    image = rom.read(IMAGE_END - 0x2FFFFF, 0x300000)[::-1]
    known = {}
    check_shared_tiles(rom, kinds)
    for kind in sorted(kinds):
        art = struct.unpack("<8I", rom.read(ENEMY_ART + 32 * kind, 32))
        for entry, first, offset, size in ((6, MOVING_TILES, art[0], art[1]), (10, STILL_TILES, art[2], art[3])):
            source = int.from_bytes(image[TILE_LISTS + 20 * kind + entry:][:4], "big")
            if not size or first + offset in known:
                continue
            tiles = known[first + offset] = nemesis(image, source)
            if len(tiles) != size:
                raise ValueError(f"enemy {kind}: {len(tiles) // 32} tiles instead of {size // 32}")
            if kind in WIDE:
                tiles = small_versions(rom, kind, tiles, art, first == MOVING_TILES, image)
            rom.replace(first + offset, rom.read(first + offset, size), tiles)


def check_shared_tiles(rom, kinds):
    """Some kinds have the same tiles.  Then all of them must get them back, or none."""
    owners = {}
    for kind in range(ENEMIES):
        art = struct.unpack("<8I", rom.read(ENEMY_ART + 32 * kind, 32))
        for first, offset, size in ((MOVING_TILES, art[0], art[1]), (STILL_TILES, art[2], art[3])):
            for tile in range(first + offset, first + offset + size, 32):
                owners.setdefault(tile, set()).add(kind)
    for tile, who in owners.items():
        if who & set(kinds) and who - set(kinds):
            raise ValueError(f"the tile at {tile:08X} belongs to the enemies {sorted(who)}, but only some of them are to change")


def small_versions(rom, kind, tiles, art, moving, image):
    rgb = [small_tiles.colours(rom.read(ENEMY_COLOURS + 32 * kind, 32))] * (len(tiles) // 32)
    if kind in ZIO:                                     # his body has other colours than the face above him: battle_zio.c
        body = [int.from_bytes(image[COLOURS_OF_ZIO + 2 * i:][:2], "big") for i in range(16)]
        body = [tuple((colour >> part & 15) * 17 for part in (0, 4, 8)) for colour in body]
        cells = struct.unpack(f"<{art[6] * art[7]}H", rom.read(ENEMY_MAPS + art[4], 2 * art[6] * art[7]))
        for tile in range(len(rgb)) if moving else {cell & 0x7FF for cell in cells[8 * art[6]:]}:
            if tile < len(rgb):
                rgb[tile] = body
    pieces = [tiles[at:at + 32] for at in range(0, len(tiles), 32)]
    return b"".join(small_tiles.plain(tile) if kind == DARK_FORCE else small_tiles.smaller(tile, rgb[i]) for i, tile in enumerate(pieces))


def moving_parts(rom, kind):
    """[(first tile that it replaces, how many tiles, [first moving tile of each picture])]"""
    def byte(at):
        return rom.read(IMAGE_END - at, 1)[0]

    def number(at, size):
        return int.from_bytes(bytes(byte(at + i) for i in range(size)), "big")

    offset = number(MOVING_PARTS + 2 * kind, 2)
    at = MOVING_PARTS + offset - (0x10000 if offset & 0x8000 else 0)
    parts = []
    for part in range(number(at, 2) + 1):
        entry = at + 2 + 6 * part
        pictures = number(number(entry + 2, 4) & 0x7FFFFFFF, 4)
        count, own_times = byte(pictures) & 0x7F, byte(pictures) & 0x80
        first = pictures + 1 + (count if own_times else 1)
        parts.append((byte(entry), byte(entry + 1), [byte(first + i) for i in range(count)]))
    return parts


def empty_edges(rom, kind, art):
    """How many columns at the left, columns at the right, and lines at the top are empty in all pictures of an enemy."""
    moving, still = rom.read(MOVING_TILES + art[0], art[1]), rom.read(STILL_TILES + art[2], art[3])
    pictures = {tile: [still[32 * tile:32 * tile + 32]] for tile in range(art[3] // 32)}
    for first, count, sources in moving_parts(rom, kind):
        for i in range(count):
            pictures[first + i] = [moving[32 * (source + i):32 * (source + i) + 32] for source in sources]
    cells = struct.unpack(f"<{art[6] * art[7]}H", rom.read(ENEMY_MAPS + art[4], 2 * art[6] * art[7]))
    columns, lines = set(), set()
    for number, cell in enumerate(cells):
        for picture in pictures.get(cell & 0x7FF, []):
            for place in range(64):                     # two dots in each byte, the left one in the upper half
                x, y = place % 8, place // 8
                if picture and picture[4 * y + x // 2] >> (0 if x & 1 else 4) & 15:
                    columns.add(number % art[6] * 8 + (7 - x if cell & 0x800 else x))
                    lines.add(number // art[6] * 8 + (7 - y if cell & 0x1000 else y))
    return (min(columns), art[6] * 8 - 1 - max(columns), min(lines)) if columns else (0, 0, 0)


# ---- battle_places.txt ----

KINDS = {"arm": ".arm\n{}", "thumb": ".thumb\n{}", "words": ".word {}", "halfwords": ".hword {}", "bytes": ".byte {}"}


def read_places():
    """[(address, kind, the game's instruction, ours)] from both lists"""
    places, kind = [], None
    for name in PLACES:
        with open(os.path.join(HERE, name), encoding="utf-8") as file:
            for number, line in enumerate(file, 1):
                line = line.split("@")[0].rstrip()
                if not line or line.startswith("#"):
                    continue
                if line in KINDS:
                    kind = line
                    continue
                match = re.fullmatch(r"([0-9A-F]{8})  (.*?) +-> (.*)", line)
                if not match or not kind:
                    raise ValueError(f"{name}, line {number}: {line}")
                places.append((int(match[1], 16), kind, match[2], match[3]))
    return places


def assemble_places(places, column, names):
    """{address: machine code} of one of the two columns."""
    with tempfile.TemporaryDirectory() as folder:
        source, compiled, linked = (os.path.join(folder, name) for name in ("a.s", "a.o", "a.elf"))
        with open(source, "w", encoding="ascii") as file:
            file.write(".syntax unified\n")
            for place in places:
                file.write(f'.section .p{place[0]:08X},"ax"\n{KINDS[place[1]].format(place[column])}\n')
        subprocess.run(["arm-none-eabi-as", "-mcpu=arm7tdmi", "-o", compiled, source], check=True)
        command = ["arm-none-eabi-ld", "-o", linked, compiled, "-e", "0"]
        command += [f"--section-start=.p{place[0]:08X}={place[0]:#x}" for place in places]
        command += [f"--defsym={name}={value:#x}" for name, value in names.items() if name.startswith("arm_")]
        subprocess.run(command, check=True, stderr=subprocess.DEVNULL)
        with open(linked, "rb") as file:
            return read_sections(file.read())


def read_sections(elf):
    """{address: contents} of all sections of an ELF file that have an address."""
    offset, size, count = struct.unpack_from("<I", elf, 32)[0], *struct.unpack_from("<HH", elf, 46)
    sections = (struct.unpack_from("<10I", elf, offset + size * i) for i in range(count))
    return {section[3]: elf[section[4]:section[4] + section[5]] for section in sections if section[3] and section[5]}


def replace_places(rom, address):
    places = read_places()
    old, new = (assemble_places(places, column, address) for column in (2, 3))
    for at, _, game, ours in places:
        if len(old[at]) != len(new[at]):
            raise ValueError(f"{at:08X}: {game} and {ours} have different lengths")
        rom.replace(at, old[at], new[at])
