"""psi_screen - Phantasy Star I on the small screen: no trembling while a map scrolls, and letters that are complete.

    lines.c           which of the 192 lines are shown, and where sprites stand
    entry.s           from the engine to lines.c and back
    font.txt          the letters, six lines high
    tile_packing.py   the format in which the game keeps its tiles

Both ROMs get the same.  The portable version shows all lines and has the letters of the game: it takes them from ORIGINAL_LETTERS.
The alternate font is fitted from its existing supplied glyphs for the GBA's seven visible lines. The original block is preserved for the 192-line portable renderer.
"""
import os
import hashlib
import subprocess
import tempfile

from rompatch import words

from . import tile_packing

HERE = os.path.dirname(os.path.abspath(__file__))
FLAGS = "-mcpu=arm7tdmi -marm -O2 -ffreestanding -fno-builtin -fomit-frame-pointer -nostdlib -nostartfiles -Wall -Wextra -Werror".split()

ROOM = (0x09270200, 0x09271438)                            # was one of the small story pictures of PSIV, in both ROMs
IMAGE = 0x082D3B80                                         # the game
LETTERS, SIGNS, SIGNS_END = 0x770C8, 0x772D9, 0x77325      # packed tiles C0-FF; packed tiles 1F0-1FB: cursor, frames : ` ? ' - !
ORIGINAL_LETTERS = ROOM[0]                                 # LETTERS to SIGNS_END as they were
LINES = 7
ALT_LETTERS, ALT_SIGNS, ALT_END = 0x76E3F, 0x7707C, 0x770C8
ALT_BACKUP = 0x09271000
ALT_MARK = b"PS1ALT01"
ALT_SHA256 = "9259a04d3dad337ac144cd25c38c81593b10adedbfd9034e70e30763a78c3ad3"

# What must fit into six lines, too.  Number in the block: its lines.
NEW_SIGNS = {
    4: "........ ...##... ...##... ........ ...##... ...##... ........",                 # :
    6: ".######. .##..##. ....##.. ...##... ........ ...##... ........",                 # ?
    11: "...##... ...##... ...##... ...#.... ........ ..###... ........",                # !
}


def apply(rom):
    put_letters(rom)
    fit_alternate_font(rom)
    address = put_code(rom)

    # The end of the routine that prepares a frame (0807FB10, runs at 03007740).  It compares and fills the table of lines itself.
    rom.replace(0x0807FD0E, bytes.fromhex("4007" "400b" "c018" "019b" "1a68" "8a42" "03d1"),
                bytes.fromhex("019a" "004c" "2047") + words(address["set_lines_entry"]) + bytes.fromhex("c046" "c046"))
    # A sprite: ADD R6,#36 and so on, 5/6 of its line.  LDR R2,=... / BX R2 instead; the address must be a multiple of 4.
    rom.replace(0x08006F96, bytes.fromhex("2436" "3200" "9200" "9219" "0532"),
                bytes.fromhex("014a" "1047" "c046") + words(address["sprite_entry"]))

    # The engine knew that letters lose lines: it had six more pictures of each, one for every place of a missing line.  BNE -> B: ours
    # are complete, so it takes every letter as it is.
    rom.replace(0x0807FC00, bytes.fromhex("14d1"), bytes.fromhex("14e0"))


def lines_of(pictures):
    """Seven pictures of a line -> both used planes of the tile: black and white.

    The last line is never seen; it repeats the most frequent one, because that needs less room."""
    white = bytes(int(line.replace(".", "0").replace("#", "1"), 2) for line in pictures)
    white += bytes([max(set(white), key=white.count)])
    return [bytes(byte ^ 0xFF for byte in white), white, bytes(8), bytes(8)]


def read_font():
    with open(os.path.join(HERE, "font.txt"), encoding="utf-8") as font_file:
        rows = [line.split() for line in font_file if len(line) > 60 and set(line.strip()) <= set(".# ")]
    letters = [[rows[block + line][column] for line in range(LINES)] for block in range(0, len(rows), LINES) for column in range(8)]
    if len(letters) != 64 or any(len(line) != 8 for letter in letters for line in letter):
        raise ValueError("font.txt: 64 letters of 7 lines with 8 dots each")
    return [lines_of(letter) for letter in letters]


def put_letters(rom):
    old = rom.read(IMAGE + LETTERS, SIGNS_END - LETTERS)
    rom.place(ORIGINAL_LETTERS, old, ROOM[1])
    signs, _ = tile_packing.unpack(old, SIGNS - LETTERS)
    for number, picture in NEW_SIGNS.items():
        signs[number] = lines_of(picture.split())
    letters, signs = tile_packing.pack(read_font()), tile_packing.pack(signs)
    if len(letters) > SIGNS - LETTERS or len(signs) > SIGNS_END - SIGNS:
        raise ValueError(f"the letters of Phantasy Star I need {len(letters)} and {len(signs)} bytes, too many")
    new = letters.ljust(SIGNS - LETTERS, b"\xFF") + signs.ljust(SIGNS_END - SIGNS, b"\xFF")
    rom.replace(IMAGE + LETTERS, old, new)


def fit_existing_glyph(tile):
    """Reduce seven supplied visible rows to six, preserving the eighth row
    as the descender. Collapse the most similar adjacent pair; prefer the
    center when tied and preserve every original ink pixel across the pair.
    This is a deterministic size adaptation, not a replacement typeface.
    """
    if any(a ^ b != 255 for a, b in zip(tile[0], tile[1])) or any(tile[2]) or any(tile[3]):
        raise ValueError("alternate glyph uses an unexpected palette")
    rows = list(tile[1][:7])
    pair = min(range(6), key=lambda i: ((rows[i] ^ rows[i+1]).bit_count(), abs(2*i-5), i))
    seven = rows[:pair] + [rows[pair] | rows[pair+1]] + rows[pair+2:] + [tile[1][7]]
    invisible = min(set(seven), key=lambda row: (-seven.count(row), row))
    white = bytes(seven + [invisible])
    return [bytes(x ^ 255 for x in white), white, bytes(8), bytes(8)]


def fit_alternate_font(rom):
    old = rom.read(IMAGE + ALT_LETTERS, ALT_END - ALT_LETTERS)
    if hashlib.sha256(old).hexdigest() != ALT_SHA256:
        raise ValueError("alternate font does not match the pinned parent")
    letters, end = tile_packing.unpack(old)
    signs, stop = tile_packing.unpack(old, ALT_SIGNS - ALT_LETTERS)
    if len(letters) != 64 or len(signs) != 12 or end != ALT_SIGNS - ALT_LETTERS or stop != len(old):
        raise ValueError("alternate font block boundaries changed")
    # Frames and the cursor remain unchanged; fit only text punctuation.
    for number in NEW_SIGNS:
        signs[number] = fit_existing_glyph(signs[number])
    letters = tile_packing.pack([fit_existing_glyph(tile) for tile in letters])
    signs = tile_packing.pack(signs)
    if len(letters) > ALT_SIGNS - ALT_LETTERS or len(signs) > ALT_END - ALT_SIGNS:
        raise ValueError("fitted alternate font exceeds its original room")
    rom.place(ALT_BACKUP, ALT_MARK + old, ROOM[1])
    rom.replace(IMAGE + ALT_LETTERS, old,
                letters.ljust(ALT_SIGNS - ALT_LETTERS, b"\xFF") +
                signs.ljust(ALT_END - ALT_SIGNS, b"\xFF"))


def put_code(rom):
    start = (ORIGINAL_LETTERS + SIGNS_END - LETTERS + 3) & ~3
    with tempfile.TemporaryDirectory() as folder:
        objects = []
        for name in ("entry.s", "lines.c"):
            objects.append(os.path.join(folder, name.rsplit(".", 1)[0] + ".o"))
            subprocess.run(["arm-none-eabi-gcc", *FLAGS, "-c", os.path.join(HERE, name), "-o", objects[-1]], check=True)
        program, binary = os.path.join(folder, "screen.elf"), os.path.join(folder, "screen.bin")
        subprocess.run(["arm-none-eabi-ld", "-T", os.path.join(HERE, "link.ld"), f"--defsym=CODE_START={start:#x}", "-o", program, *objects],
                       check=True, cwd=folder)
        subprocess.run(["arm-none-eabi-objcopy", "-O", "binary", "-j", ".text", program, binary], check=True)
        listing = subprocess.run(["arm-none-eabi-nm", program], capture_output=True, text=True, check=True).stdout
        with open(binary, "rb") as code:
            rom.place(start, code.read(), ALT_BACKUP)
    return {name: int(address, 16) for address, _, name in (line.split() for line in listing.splitlines())}
