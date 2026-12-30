"""The FM sound chip YM2612 for the text adventures (made as R4).

fm_engine.s computes one slot of 228 samples in ARM code from fast memory.  It sounds like the original chip: the C model
fm_model/fm_model.c does the same bit for bit, and that model was compared with recordings of an exact emulation
(docs/reference/FM_R4.md).  The parts of the first FM engine that are still in use are the ones that start it.

The adventures copy their fast code from the ROM (IWRAM_IMAGE) into fast memory at 03000000 when they start.  The engine
replaces parts of that image that belonged to the first FM engine and to a mixer that was never used.
"""
import os

from rompatch import link, words

from . import fm_tables

HERE = os.path.dirname(os.path.abspath(__file__))
IWRAM_IMAGE = 0x08728608 - 0x03000000                     # add an address in fast memory to get the place in the ROM

# section in fm_engine.s: its room in fast memory, and the CRC32 of what was there before
FAST_ROOMS = {
    ".f0": (0x03000014, 0x03000168, 0x0F28D95F),
    ".f1": (0x03003C60, 0x03003E50, 0xE6EEA7B9),          # the last 16 bytes are the state of the save menu (saves.py)
    ".main": (0x03004AF4, 0x030055B0, 0x6360841C),
    ".f3": (0x03005D80, 0x03006280, 0xF38C4930),
}
SLOW_ROOM = (0x09210400, 0x09210A40)                      # tables and rare code stay in the ROM
FEEDBACK_WAVES = 0x09213700
FEEDBACK_WAVES_END = 0x09218C00


def apply(rom):
    sections, at = link([os.path.join(HERE, "fm_engine.s")], os.path.join(HERE, "fm_engine.ld"),
                        generated={"fm_tables_fast.inc": fm_tables.fast_tables(), "fm_tables_slow.inc": fm_tables.slow_tables()})
    for name, (start, end, old_crc32) in FAST_ROOMS.items():
        rom.reuse(IWRAM_IMAGE + start, IWRAM_IMAGE + end, old_crc32, sections[name], clear_rest=True)
    rom.place(SLOW_ROOM[0], sections[".rom"], SLOW_ROOM[1])
    rom.place(FEEDBACK_WAVES, fm_tables.feedback_waves(), FEEDBACK_WAVES_END)
    rom.replace(IWRAM_IMAGE + 0x03004AEC, words(0x0920DA55), words(at["ta_slot"]))
