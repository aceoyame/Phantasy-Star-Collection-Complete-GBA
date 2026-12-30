"""Phantasy Star Gaiden: random numbers of the 8-bit engine, and the option window (folder gaiden/)."""
import os
import sys

from rompatch import assemble

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "gaiden"))

import gaiden_options                                     # noqa: E402  (the path has to be set first)

GAIDEN_IMAGE = 0x09EF2D50                                 # the cartridge, 256 KB, at the same place in both ROMs


def apply(rom):
    # LD A,R gave no real random numbers, so that no random battle ever started
    parts = assemble(os.path.join(HERE, "gaiden_random.s"), {".j12": 0x08C96A18, ".newc": 0x0920FDA8})
    rom.replace(0x08C96A18, "18009fe5b000d0e1007027e07f7007e2", parts[".j12"])
    rom.place(0x0920FDA8, parts[".newc"], 0x0920FE00)

    gaiden_options.apply(rom, GAIDEN_IMAGE)
