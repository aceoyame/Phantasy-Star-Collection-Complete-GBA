"""IV-16: keep the existing Flash effect visible for a bounded, readable hold.

Do not change the shared one-frame duration, renderer, sprites, palette,
sound identifiers or damage logic. This is a local readability adjustment,
not a claim of matching an external reference sequence.
"""
from rompatch import PatchError, words

DRAW = 0x088A6358
FRAME = 0x088A38B0
ART = 0x09475028
# The last unused byte of the 6144-byte duration/pose region reserved
# by psiv_breath.install_poses; seven acid holds occupy the preceding bytes.
HOLD = 0x4784C + 6144 - 1
FRAMES_PER_RECORD = 6

def apply(rom):
    if rom.read(DRAW + 31 * 10, 10) != bytes.fromhex("4c00030102d6192b1600"):
        raise PatchError("Unexpected Flash drawing descriptor")
    existing = (
        "5200010184030000c2ad0100",
        "5300010184030000dcad0100",
        "54000101840300000eae0100",
    )
    for i, record in enumerate(existing, 76):
        if rom.read(FRAME + 12 * i, 12) != bytes.fromhex(record):
            raise PatchError("Unexpected Flash frame record")
    if rom.read(ART + HOLD - 7, 8) != b"\x04" * 7 + b"\x00":
        raise PatchError("Unexpected reserved duration bytes")
    if rom.read(ART + 0x384, 1) != b"\x01":
        raise PatchError("Unexpected shared duration")
    # Touch only the new isolated byte and three complete timing pointers.
    rom.replace(ART + HOLD, b"\x00", bytes([FRAMES_PER_RECORD]))
    for i in range(76, 79):
        rom.replace(FRAME + 12 * i + 4, words(0x384), words(HOLD))
