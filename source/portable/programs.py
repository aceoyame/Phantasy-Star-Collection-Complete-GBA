"""The programs of the collection that z80/translate.py and m68000/translate.py turn into C.

Each one is a cartridge image inside the finished ROM.  places/NAME.txt are the places that the program only reaches through
computed jumps; test/lockstep.c and test/lockstep_md.c collect them.
"""
import os
import hashlib
import struct
import zlib
from dataclasses import dataclass, field


@dataclass
class Program:
    name: str
    place: int                                              # in the ROM
    size: int
    engine_codes: dict = field(default_factory=dict)        # place in the image: the bytes of the original


PROGRAMS = [
    Program(
        "phantasy_star_1", 0x2D3B80, 0x80000,
        # The 8-bit engine of the GBA has additional instructions.  Each one does the work of the whole loop behind it, much
        # faster.  Portable code needs the original instructions.
        engine_codes={
            0x05ACF: "fd 6e",                                # ld l,(iy+1): finds the picture of a person
            0x065B6: "a3",                                   # outi: tiles go to the video chip
            0x06E11: "7e", 0x06E1A: "a0", 0x06E29: "a0", 0x06E33: "7e",      # unpacks tiles
            0x075A7: "a0", 0x075B6: "a0", 0x07640: "a0", 0x07650: "a0", 0x07731: "a0", 0x07741: "a0",      # ldi: parts of the map
            0x076AC: "a3", 0x076E8: "a3",                    # outi: the map goes to the video chip
            0x7912F: "cb 01", 0x79143: "12", 0x7915A: "a0",  # unpacks the pictures of the dungeons
            0x79181: "7e", 0x79191: "7e", 0x791A1: "7e", 0x791B1: "7e", 0x791C1: "7e", 0x791D1: "7e", 0x791E1: "7e", 0x791F1: "7e",
        }),
    Program("adventure", 0x353B80, 0x20000),
    Program("gaiden", 0x1EF2D50, 0x80000),
]


def cartridge_image(rom, program):
    image = bytearray(rom[program.place:program.place + program.size])
    for place, original in program.engine_codes.items():
        original = bytes.fromhex(original)
        image[place:place + len(original)] = original
    return bytes(image)


# ---- the eight text adventures, for the Mega Drive ----
#
# 0-1FFFF is a library that all of them share.  20000-2BFFF is the game itself: it copies itself to the RAM and runs there.  It
# calls the library through a list of JMP instructions, also in the RAM, made from the list of addresses at 61FE.
#
# Nei's adventure is not complete in the collection: some pieces with code and texts are missing, because the GBA has them as
# native code and in its own text format.  They come from nei_complete(), which reads them from the collection ROM itself; build_portable.py puts them into the program (nei_pieces.h).

ADVENTURES = ["anne", "rudger", "kinds", "shilka", "amia", "huey", "eusis", "nei"]
ADVENTURE_LIST = 0x5414                                     # in the ROM: title, image, size, kind of each one
GBA_ROM, PIECE, PIECES = 0x08000000, 0x1000, 64
NEI_PACKED_TABLE, NEI_PAGE_TABLE, NEI_COPIED = 0x1FE6650, 0x1FFE2F8, [(60, 0x1FFE640), (61, 0x1F42A94)]   # where the ROM keeps them
RAM_PROGRAM = ["ff0000", "c000", "20000"]                   # runs at, size, from
LIBRARY_LIST = 0x61FE
SUM_TEST = bytes.fromhex("671e 23fc c0000000 00c00004 723f 33fc 000e")
SOUND_DRIVER, SOUND_DRIVER_SIZE = 0x956E, 0xFE6             # Z80 code, for its RAM at 0


def adventure_pieces(rom, number):
    """The image is a list of addresses of pieces of 4 KB; bit 0 is a mark."""
    pieces = struct.unpack_from("<I", rom, ADVENTURE_LIST + 16 * number + 4)[0] - GBA_ROM
    addresses = struct.unpack_from(f"<{PIECES}I", rom, pieces)
    return [rom[(address & ~1) - GBA_ROM:(address & ~1) - GBA_ROM + PIECE] for address in addresses]


def _packed_page_table(rom, table):
    """64 pages of 4 KB, found through a table of 64 addresses.  A page with its mark bit set is stored as it is; the rest are packed."""
    image = bytearray()
    for pointer in struct.unpack_from("<64I", rom, table):
        i = (pointer & ~1) - GBA_ROM
        if pointer & 1:
            image += rom[i:i + PIECE]
            continue
        page = bytearray()
        while len(page) < PIECE:
            flags = rom[i]
            i += 1
            for bit in range(8):
                if len(page) == PIECE:
                    break
                if flags >> bit & 1:
                    v = rom[i] + 256 * rom[i + 1]
                    i += 2
                    for _ in range((v & 15) + 3):
                        page.append(page[-(1 + (v >> 4))])
                else:
                    page.append(rom[i])
                    i += 1
        assert len(page) == PIECE
        image += page
    return image


def _unpacked_page(rom, i):
    """A page that starts with 16 and its size, 4096, then flags whose first bit comes first."""
    assert rom[i] == 16 and int.from_bytes(rom[i + 1:i + 4], "little") == PIECE
    page = bytearray()
    i += 4
    while len(page) < PIECE:
        flags = rom[i]
        i += 1
        for bit in range(8):
            if len(page) == PIECE:
                break
            if flags & (128 >> bit):
                x, y = rom[i], rom[i + 1]
                i += 2
                for _ in range((x >> 4) + 3):
                    page.append(page[-1 - ((x & 15) * 256 + y)])
            else:
                page.append(rom[i])
                i += 1
    assert len(page) == PIECE
    return page


def nei_complete(rom):
    """Nei's whole adventure, 256 KB.  The ROM keeps all of it, packed; the adventure list leaves out some of its pieces."""
    image = _packed_page_table(rom, NEI_PACKED_TABLE)
    for number, pointer in enumerate(struct.unpack_from("<64I", rom, NEI_PAGE_TABLE)):
        if pointer:
            image[number * PIECE:(number + 1) * PIECE] = _unpacked_page(rom, pointer - GBA_ROM)
    for number, address in NEI_COPIED:
        image[number * PIECE:(number + 1) * PIECE] = rom[address:address + PIECE]
    return bytes(image)


def nei_pieces(rom):
    """The pieces that are missing in the collection: their number and content."""
    complete = nei_complete(rom)
    for number, piece in enumerate(adventure_pieces(rom, ADVENTURES.index("nei"))):
        right = complete[number * PIECE:(number + 1) * PIECE]
        if piece != right:
            yield number, right


def adventure_image(rom, number):
    pieces = adventure_pieces(rom, number)
    if ADVENTURES[number] == "nei":
        for missing, piece in nei_pieces(rom):
            pieces[missing] = piece
    image = b"".join(pieces)
    # The English translation adds up the whole image and stops with a red picture if the sum is wrong.  It is, because the
    # collection has left out unused parts.  BEQ becomes BRA: the sum is always right.  pc/adventures.c does the same.
    return image.replace(SUM_TEST, bytes([0x60]) + SUM_TEST[1:])


def library_routines(image):
    count = struct.unpack_from(">H", image, LIBRARY_LIST)[0] + 1
    return struct.unpack_from(f">{count}H", image, LIBRARY_LIST + 2)


def sound_driver(image, start=SOUND_DRIVER, size=SOUND_DRIVER_SIZE):
    """As the translator for the Z80 wants it: a bank of 16 KB."""
    return image[start:start + size].ljust(0x4000, b"\0")


# ---- Phantasy Star II, III and IV, from the original cartridges ----
#
# Their images are not in this project.  Whoever has them puts them into the folder originals/, under any name.


@dataclass
class Original:
    name: str
    title: str
    crc32: int
    driver: tuple                                           # program for the Z80: where it is in the image, size
    changes: dict = field(default_factory=dict)             # address: (old bytes, new bytes)
    hooks: dict = field(default_factory=dict)               # name: address

    def changed(self, image):
        image = bytearray(image)
        for address, (old, new) in self.changes.items():
            old, new = bytes.fromhex(old), bytes.fromhex(new)
            assert image[address:address + len(old)] == old and len(old) == len(new), f"{self.name}: {address:X} is not as expected"
            image[address:address + len(new)] = new
        return bytes(image)


# The controller of the Mega Drive had three buttons.  In the towns of II and III, A talks and C opens the menu; in the menus C
# (in III also A) says yes and B says no.  The GBA has only two, and there the GBA version lets C talk and A open the menu.  Its
# button A stands for C, its button B for B and A.  So A always talks and says yes, and B opens the menu and says no.
BTST_A, BTST_C = "0006", "0005"
TWO_BUTTONS_2 = {0x9A02: (BTST_C, BTST_A), 0xD7F6: (BTST_A, BTST_C)}
TWO_BUTTONS_3 = {0x2E64: (BTST_C, BTST_A), 0x2E72: (BTST_A, BTST_C)}

# Places where the collection has changed the games (HOOK in m68k.h).  What happens there: collection/ps2_hooks.c and its neighbours.
HOOKS_2 = {
    "PS2_PAUSE": 0x5E20,                                    # once a frame: was START pressed?
    "PS2_TEXT_NUMBER": 0x11114,                             # a text begins, D0 = its number
    "PS2_TEXT_ADDRESS": 0x1113A,                            # A1 = where it is
    "PS2_HOME": 0xB1CA,                                     # the party is put together: behind the question if Climatrol is over
    "PS2_ENDING": 0xE45C,
    "PS2_WINDOW": 0x939C,                                   # a window opens: A1 = its record, D0 = its number times 8
    "PS2_MENU": 0xF7D2,                                     # once a frame while the game's own menu is open
    "PS2_LAST_PAGE": 0x77A8,                                # of the ending: the screen is black after Shir's page
    # the options
    "PS2_ENEMY": 0x92E,                                     # the values of an enemy are in his record, A6
    "PS2_HIT": 0x2768,                                      # D0 = dexterity, times 256 comes next
    "PS2_SHINB": 0x22D2,                                    # calls the routine that says if the technique works
    "PS2_TECHNIQUE": 0xA624,                                # in the field: jumps to the effect of a technique
    "PS2_TOWER": 0xC0A6,                                    # the text on the roof of the Central Tower was chosen
    "PS2_GUM": 0xC8DC,                                      # the text of the inventor of the gum was chosen
    "PS2_EXPERIENCE": 0xF2CC,                               # D0 = for everybody
    "PS2_MESETA": 0xF312,                                   # D0 = for the purse
    "PS2_ESCAPE": 0xF47A,                                   # D0 = random number to compare
    "PS2_NAME_IN_TEXT": 0x112A2,                            # A3 = name of somebody that comes into a text
    "PS2_SAVE_BEGINS": 0xD610,
}
HOOKS_3 = {
    "PS3_PAUSE": 0x6D68,                                    # once a frame: was START pressed?  D1 = buttons
    "PS3_ENEMIES": 0xD3BE,                                  # the enemies of a battle are known, D0 = how many
    "PS3_ENDING": 0x5822,

    # what the options do: collection/ps3_options.c
    "PS3_ENEMY": 0xD516,                                    # the record of an enemy is complete, A0 = its place
    "PS3_REWARDS": 0xED5A,                                  # a battle is won, its experience and Meseta are at 80h and 84h of A6
    "PS3_NO_TP_1": 0xE706,                                  # not enough TP for a technique: what comes next is decided
    "PS3_NO_TP_2": 0xE7A8,
    "PS3_MAP_READY": 0x75AC,                                # the properties of a new map are nearly complete
    "PS3_ESCAPIPE": 0x8C00,                                 # Z = it does not work here
    "PS3_NEW_HERO": 0x17AB8,                                # the next generation begins

    # names: collection/ps3_names.c
    "PS3_TEXT": 0x10038,                                    # A0 = a text that will be written into a window
    "PS3_NAME_IN_TEXT": 0x100AE,                            # A0 = a name for this place in a text

    # tunnels: collection/ps3_tunnels.c
    "PS3_DOOR": 0x26BC,                                     # A5 = a door, Z = its stone was not found
    "PS3_DOOR_USED": 0x2706,                                # the text about the stone will be shown
    "PS3_NEXT_MAP": 0x1A22,
    "PS3_ENEMIES_OF_MAP": 0xD326,                           # D0 = map
    "PS3_ENEMIES_OF_PLACE": 0xD342,                         # D0, D1 = where the party is, D2 = width of the map
}
HOOKS_4 = {
    # collection/ps4_hooks.c
    "PS4_WINDOW_TEXT": 0x5920E,                             # the window of START: A0 = its rows
    "PS4_WINDOW_NAME": 0x59240,                             # D1 = the line of the name at its lower edge
    "PS4_WINDOW_ROWS": 0x5925E,                             # D0 = number of the last row
    "PS4_WINDOW_CHOICE": 0x592C8,                           # a row was chosen
    "PS4_FIELD_BUTTONS": 0x55FB0,                           # once a frame on a map: which buttons were pressed?
    "PS4_VEHICLE_BUTTONS": 0x56024,                         # the same in a vehicle
    "PS4_FIELD": 0x55FD4,                                   # once a frame while Chaz stands still: was a button pressed?
    "PS4_LOAD_MAP": 0x51790,
    "PS4_ENEMIES_OF_MAP": 0x7E12,                           # a battle begins: which group of enemies?
    "PS4_ENEMIES": 0x7F22,                                  # the enemies are known
    "PS4_BACKGROUND": 0x6C24,                               # D0 = number of the picture behind the battle
    "PS4_ENDING": 0x78F3E,

    # what the options do: collection/ps4_options.c
    "PS4_ENEMY": 0x804A,                                    # A1 = the record of an enemy, its values are complete
    "PS4_EXPERIENCE": 0x3042,                               # D1 = for everybody
    "PS4_MESETA": 0x30F2,                                   # D1 = for the purse
    "PS4_ENEMY_GROUPS": 0x7E9E,                             # the table of all groups is unpacked at FF0000
    "PS4_CURE": 0x6400,                                     # D2 = effect 13h to 16h, A4 = the record of whom it cures
    "PS4_ELEMENT": 0x27C2,                                  # D0 = a thing in somebody's hand: its element?
    "PS4_NEW_LEVEL": 0x4146,                                # the values of somebody have grown
    "PS4_ABSENT_LEVEL": 0x3FC0,                             # the next one of all eleven people
    "PS4_ELSYDEON": 0x78A3C,                                # Chaz holds it
    "PS4_TELEPIPE_LIST": 0x5C946,                           # collection/ps4_world.c: the list of towns looks at the buttons
    "PS4_RYUKA_LIST": 0x608DE,
    "PS4_THING_IS_USED": 0x5B756,                           # a thing, not Telepipe or Escapipe: MAP shows the planet
    "PS4_DIALOGUE": 0x53F10,                                # collection/ps4_names.c: a bank of dialogue is unpacked, A1 = its end
}

ORIGINALS = [
    Original("phantasy_star_2", "Phantasy Star II (USA, Europe, Rev A), 768 KB", 0x904FA047, (0xBDC2A, 0x1AAE), TWO_BUTTONS_2, HOOKS_2),
    Original("phantasy_star_3", "Phantasy Star III (USA, Europe, Korea), 768 KB", 0xC6B42B0F, (0x757B8, 0xFCC), TWO_BUTTONS_3, HOOKS_3),
    Original("phantasy_star_4", "Phantasy Star IV (USA), 3 MB", 0xFE236442, (0xD153E, 0x522), hooks=HOOKS_4),
]


# SHA-256 values from the exact verified original inputs. The CRC32
# remains a useful identification hint; it is not the identity check.
ORIGINAL_SHA256 = {
    "phantasy_star_2": "a0bd97f5aaa67301923ccc367511606bd3471ea9542919165311d4a23a2b696b",
    "phantasy_star_3": "cb837a2b10b8d219d844a55d8ec25581a57152f5ee8361ab62389354170a21d5",
    "phantasy_star_4": "511f35cc11f88316f8b8940e28ab298bd75a4da193672a80172884d6eb913b6a",
}


def find_originals(folder):
    """Identify available originals by exact hash, under any filename."""
    images = {}
    expected = {sha: name for name, sha in ORIGINAL_SHA256.items()}
    sizes = {0xC0000, 0x300000}
    for name in sorted(os.listdir(folder)) if folder and os.path.isdir(folder) else []:
        path = os.path.join(folder, name)
        if not os.path.isfile(path) or os.path.getsize(path) not in sizes:
            continue
        with open(path, "rb") as image_file:
            data = image_file.read()
        identity = expected.get(hashlib.sha256(data).hexdigest())
        if identity:
            images[identity] = data
    return [(o, o.changed(images[o.name])) for o in ORIGINALS if o.name in images]
