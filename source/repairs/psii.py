"""Phantasy Star II: a repair of the option NAMES.

What the options do and how they were checked: docs/OPTIONS.md.  Most repairs of II are in ingame/ps2_things.c.
"""
import os

from rompatch import assemble

HERE = os.path.dirname(os.path.abspath(__file__))


def apply(rom):
    # NAMES: also with a hero whose name is shorter than four letters
    length = assemble(os.path.join(HERE, "psii_names.s"), {".length": 0x0872DE18}, {"next_text": 0x0872DED8})
    rom.replace(0x0872DE18, "01007ce32d00001a08009ae5010c10e32a00000a", length[".length"])
    repair_sound_buffer(rom)


def repair_sound_buffer(rom):
    """II-02: relocate PSII DirectSound A DMA1 buffer from 0x03000840 to 0x02035A00.

    The original 704-byte (2 x 352) buffer at 0x03000840..0x03000AFF had zero guard bytes
    before a live audio struct at 0x03000B00..0x03000B13 holding ROM pointers. On game load,
    DMA1 prefetched 0x03000B04..0x03000B13 straight into FIFO_A, causing an ~8.45 ms click
    (peak 22,998). Moving the buffer to 0x02035A00..0x02035DFF provides 320 bytes of trailing
    zero guard space.
    """
    import struct
    old = struct.pack("<I", 0x03000840)
    new = struct.pack("<I", 0x02035A00)
    for ptr in (0x08082CD4, 0x08082CF4, 0x081568CC):
        rom.replace(ptr, old, new)
