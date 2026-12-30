"""Saves for the eight text adventures (made as R6).

save_menu.c is the menu, save_records.h the format of the saves, save_machine.c what depends on the GBA; save_hook.s calls the menu
once per round of the game.
"""
import os

from rompatch import arm_branch, link, words

from .fm_engine import IWRAM_IMAGE

HERE = os.path.dirname(os.path.abspath(__file__))
STATE = 0x03003E40                                        # struct State in save_menu.h, 16 bytes in fast memory

# section in save_menu.ld: the room, and the CRC32 of what was there (parts of the first FM engine that are no longer used)
ROOMS = {
    ".a": (0x0920E710, 0x0920F700, 0x8BF46496),
    ".b": (0x0920E160, 0x0920E680, 0x8C4AE23D),
    ".c": (0x09211100, 0x09211530, 0x1993149A),           # empty
}


def apply(rom):
    sections, at = link([os.path.join(HERE, name) for name in ("save_menu.c", "save_machine.c", "save_hook.s")],
                        os.path.join(HERE, "save_menu.ld"), c_flags=["-Os", "-fno-builtin", "-ffunction-sections", "-Wall"])
    for name, (start, end, old_crc32) in ROOMS.items():
        rom.reuse(start, end, old_crc32, sections[name])
    if any(rom.read(IWRAM_IMAGE + STATE, 16)):
        raise ValueError("the state of the save menu must be 0 when a game starts")
    rom.replace(0x086E2978, words(0xEB1544C0), arm_branch(0x086E2978, at["save_hook"], link=True))
