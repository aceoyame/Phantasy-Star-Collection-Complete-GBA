"""gaiden_options.py - Phantasy Star Gaiden: the option window and what the options do.

Everything here is Z80 code inside the game's own cartridge image:

    bank1.asm            the START button in the field, and "a save was read or written"
    bank2.asm            short calls from the battle code
    bank3.asm            the options themselves: rewards, damage, encounters
    options_window.asm   the window (part of bank3)
    lists.asm            the lists of the debug menu and New Game Plus (part of bank3); contents: ingame/gaiden_menu.c

The words of the window are in this file.
"""
import os
import subprocess
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
BANK_SIZE = 0x4000

# ---- the words of the window ----

OPTIONS = {
    "Money": ["x0.5", "x1", "x2", "x3", "x4"],
    "Experience": ["x0.5", "x1", "x2", "x3", "x4"],
    "Enemies": ["Easy", "Original", "Hard", "Very Hard"],
    "Encounters": ["Off", "12.5%", "25%", "50%", "75%", "100%", "150%", "200%"],
}
MOST_LETTERS = 48                             # the window has room for so many different letters
LAST_COLUMN = 19


def window_text():
    """The words as Z80 data: the letters that occur, then every word as numbers of these letters."""
    letters = sorted(set("".join(list(OPTIONS) + sum(OPTIONS.values(), [])) + " "))
    assert len(letters) <= MOST_LETTERS

    def word(text):
        return "        defb " + ",".join(str(letters.index(letter)) for letter in text) + ",255"

    lines = ["GLYPH:  defb " + ",".join(str(ord(letter)) for letter in letters), "GLYPHE:", "LABELS:"]
    lines += [word(name) for name in OPTIONS]
    lines.append("VALUES:")                               # per option: first column, address of the first value
    for number, values in enumerate(OPTIONS.values()):
        lines += [f"        defb {LAST_COLUMN - max(map(len, values))}", f"        defw V{number}"]
    for number, values in enumerate(OPTIONS.values()):
        width = max(map(len, values))
        lines += [f"V{number}:"] + [word(value.rjust(width)) for value in values]
    return "\n".join(lines) + "\n"


# ---- assembling ----


def assemble(name):
    """Returns the code of a file and its labels."""
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, "text.asm"), "w", encoding="ascii") as text_file:
            text_file.write(window_text())
        output, label_file = os.path.join(folder, "out"), os.path.join(folder, "labels")
        command = ["z80asm", "-I", HERE, "-I", folder, "-L" + label_file, "-o", output, os.path.join(HERE, name)]
        result = subprocess.run(command, capture_output=True, text=True, check=False)
        if result.returncode:
            raise RuntimeError(result.stderr)
        labels = {}
        with open(label_file, encoding="ascii") as lines:
            for line in lines:                            # "name:  equ $1234"
                fields = line.replace(":", " ").split()
                if len(fields) >= 3 and fields[1] == "equ":
                    labels[fields[0]] = int(fields[2].strip("$h"), 16)
        with open(output, "rb") as output_file:
            return output_file.read(), labels


# ---- where everything goes ----

BANK1_CODE, BANK1_ROOM = 0x7CC0, 816
BANK2_CODE, BANK2_ROOM = 0x7F3F, 193
BANK3_CODE, BANK3_ROOM = 0x6EC0, 4416


def z80_call(address):
    return b"\xcd" + address.to_bytes(2, "little")


def z80_jump(address):
    return b"\xc3" + address.to_bytes(2, "little")


def apply(rom, image):
    """image: the GBA address of the cartridge."""
    def place_of(bank, address):
        return image + (address if bank == 0 else bank * BANK_SIZE + (address & 0x3FFF))

    def change(bank, address, old, new):
        rom.replace(place_of(bank, address), old, new)

    def entry(table, number):
        """bank2.asm and bank3.asm begin with a table of jumps."""
        return table + 3 * number

    bank1, labels = assemble("bank1.asm")
    bank2, _ = assemble("bank2.asm")
    bank3, _ = assemble("bank3.asm")
    rom.place(place_of(3, BANK3_CODE), bank3, place_of(3, BANK3_CODE) + BANK3_ROOM)
    rom.place(place_of(2, BANK2_CODE), bank2, place_of(2, BANK2_CODE) + BANK2_ROOM)
    rom.place(place_of(1, BANK1_CODE), bank1, place_of(1, BANK1_CODE) + BANK1_ROOM)

    # random battles: PUSH HL / LD HL,enc / far call / POP HL / JR NC,+3 / three free bytes
    far_call = b"\x21" + entry(BANK3_CODE, 0).to_bytes(2, "little") + bytes.fromhex("cd2903")
    change(0, 0x3690, "3a2dc5b7200a3a40c347ed5fb8dca336",
           b"\xe5" + far_call + bytes.fromhex("e1dca3361803") + bytes(3))

    # field: button 2 = the game's menu, START = options
    change(0, 0x0919, "3a74c0cb6f281b", b"\x21" + BANK1_CODE.to_bytes(2, "little") + bytes.fromhex("cd1303c8"))

    # rewards
    change(2, 0x425B, "ed5b3ec8", z80_call(entry(BANK2_CODE, 0)) + b"\0")
    change(2, 0x4335, "7ab3c8d5", z80_call(entry(BANK2_CODE, 1)) + b"\xd5")

    # damage
    change(2, 0x592D, "cd3a72", z80_call(entry(BANK2_CODE, 2)))
    change(2, 0x6142, "cd3a72", z80_call(entry(BANK2_CODE, 3)))
    change(2, 0x5F64, "3a4ac8", z80_call(entry(BANK2_CODE, 4)))
    change(2, 0x50D8, "3e41324ac8", z80_call(entry(BANK2_CODE, 5)) + bytes(2))
    change(2, 0x5105, "3e41324bc8", z80_call(entry(BANK2_CODE, 6)) + bytes(2))
    change(2, 0x50E9, "214100", z80_call(entry(BANK2_CODE, 7)))
    change(2, 0x5116, "214100", z80_call(entry(BANK2_CODE, 8)))

    # heroes that join, saves, the ending: ingame/gaiden_plus.c
    change(2, 0x66DE, "dd7e00", z80_call(entry(BANK2_CODE, 9)))
    change(1, 0x7AF7, "21f9c4", z80_call(labels["loaded"]))
    change(1, 0x7B44, "3e0032fcff", z80_call(labels["saved"]) + bytes(2))
    change(3, 0x4B56, "c3436a", z80_jump(entry(BANK3_CODE, 10)))
