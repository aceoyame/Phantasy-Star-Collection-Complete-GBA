"""Input preflight for the portable builder.

The collection image remains a shared dependency. A zero/erased directory
entry or piece is absent. Unexpected nonzero pointers are corruption,
not a license to swallow an input error.
"""
import struct

COLLECTION_SIZE = 0x2000000
BASE = 0x08000000
TA_DIR = 0x5414
TA_COUNT = 8
PIECE = 0x1000
PIECES = 64
FULL_MASK = (1 << TA_COUNT) - 1
ABSENT = (0, 0xffffffff)
GBA_SELECTION = 0x5794
GBA_MARKER = b"PTA1"


def adventure_mask(rom, mode="auto"):
    if len(rom) != COLLECTION_SIZE:
        raise ValueError("collection input must be exactly 32 MiB")
    if mode == "none":
        return 0
    if mode not in ("auto", "all"):
        raise ValueError("unknown text-adventure selection")
    mask = 0
    for index in range(TA_COUNT):
        pointer, = struct.unpack_from("<I", rom, TA_DIR + 16 * index + 4)
        if pointer in ABSENT:
            continue
        offset = pointer - BASE
        if offset < 0 or offset > len(rom) - PIECES * 4 or offset & 3:
            raise ValueError(f"text-adventure {index + 1}: invalid piece table")
        missing = False
        for pointer in struct.unpack_from("<64I", rom, offset):
            if pointer in ABSENT:
                missing = True
                continue
            offset = (pointer & ~1) - BASE
            if offset < 0 or offset > len(rom) - PIECE:
                raise ValueError(f"text-adventure {index + 1}: invalid piece address")
        if not missing:
            mask |= 1 << index
    if rom[GBA_SELECTION:GBA_SELECTION+4] == GBA_MARKER:
        declared, check = rom[GBA_SELECTION+4:GBA_SELECTION+6]
        if declared ^ check != FULL_MASK:
            raise ValueError("invalid GBA availability marker")
        mask &= declared
    if mode == "all" and mask != FULL_MASK:
        raise ValueError("all eight embedded text adventures are required")
    return mask
