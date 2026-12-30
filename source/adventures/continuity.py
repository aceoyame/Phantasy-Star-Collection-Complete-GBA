"""No more gaps in the music (made as R3).

The music of the adventures is computed while the game runs and played from a ring buffer.  Two things emptied the ring:

    1. Building a picture took so long that nobody computed music in the meantime.  tiles.s holds faster versions of the three
       loops that do most of that work.  They run from the stack, which is in fast memory, and give the same picture bit for bit.
    2. After such a gap the ring was cleared and started again from the beginning.  ring_restart.s goes on at the place where
       the sound had stopped.

The loops that decode graphics also ask for new music more often now.
"""
import os

from rompatch import arm_branch, arm_jump, assemble_at, words

HERE = os.path.dirname(os.path.abspath(__file__))
TILES = 0x0920F780
RING_RESTART = 0x0920FE00
ROOM_END = 0x09210400


def thumb_jump(target, aligned=True):
    """A Thumb jump to any address: LDR R3,=target / BX R3.  A NOP keeps the constant on a multiple of four."""
    return bytes.fromhex("004b1847" if aligned else "014b1847c046") + words(target)


def apply(rom):
    code, at = assemble_at(os.path.join(HERE, "tiles.s"), TILES)
    rom.place(TILES, code, RING_RESTART)
    rom.replace(0x08C28A60, "0026f143de4a1180", thumb_jump(at["build_entry"]))
    rom.replace(0x08C2897E, "2948406a022800d289e1", thumb_jump(at["verify_entry"], aligned=False))
    rom.replace(0x0925024C, "0120d0e4800012e3", arm_jump(at["fill_entry"]))

    code, at = assemble_at(os.path.join(HERE, "ring_restart.s"), RING_RESTART)
    rom.place(RING_RESTART, code, ROOM_END)
    rom.replace(0x0920F778, words(0x08C4D840), words(at["stop_entry"]))
    rom.replace(0x08C77F2C, "0f1001e20010c9e5", arm_jump(at["produced_entry"]))
    rom.replace(0x0920D840, "0f402de9", arm_branch(0x0920D840, at["init_entry"]))

    # Three graphics decoders look now and then whether the music needs work: whenever the low bits of their counter are zero.
    # LSLS R0,Rn,#32-bits is the instruction that looks at these bits.
    rom.replace(0x0872F44E, "9005", "9007")               # 10 bits -> 2: every 4 rounds instead of 1024
    rom.replace(0x0872F84C, "1006", "1007")               # 8 bits -> 4: every 16 rounds instead of 256
    rom.replace(0x0872FCBC, "7005", "3007")               # 11 bits -> 4: every 16 rounds instead of 2048
