"""The adventures run at an even speed, load faster and write their text faster (made as R5).

pacing.s            one round of the game per real picture, music between the rounds, an emulated save chip that is in order
loading_loops.c/.s  three loops of the original programs that do most of the loading, as native code
"""
import os

from rompatch import arm_branch, link, words

HERE = os.path.dirname(os.path.abspath(__file__))
ROOM = (0x09210A40, 0x09211100)


def apply(rom):
    sources = [os.path.join(HERE, name) for name in ("pacing.s", "loading_loops.s", "loading_loops.c")]
    sections, at = link(sources, os.path.join(HERE, "speed.ld"), c_flags=["-O2"])
    rom.place(ROOM[0], sections[".text"], ROOM[1])

    # pacing.s: each routine is entered by a branch in place of one instruction, and carries that instruction itself
    for address, old, routine in (
        (0x086E2298, 0xEAFE1ED8, "ta_pace"),              # waiting for the next picture
        (0x086E2BA4, 0xEA2DCD15, "ta_rate"),              # may a new picture be shown already?
        (0x086E21B8, 0xE59F0060, "ta_service"),           # "compute music if some is needed"
        (0x086E20C8, 0xE92D4800, "ta_eeload"),            # the save chip of the cartridge is loaded
        (0x09047944, 0xE1D120B6, "ta_vbwait"),            # waiting for the end of the picture inside a screen update
    ):
        rom.replace(address, words(old), arm_branch(address, at[routine]))

    # The 68000 code of the games was translated in groups of routines; this table has one entry per group.
    rom.replace(0x08728154, words(0x086EAD31), words(at["ta_grp1"]))
    rom.replace(0x08728158, words(0x086EDAF5), words(at["ta_grp2"]))

    # Clearing a page: a DMA that reads its zero from one fixed address instead of a whole block of zeros
    rom.replace(0x08729730, words(0x84802580), words(0x85002580))

    # Text appears letter by letter.  The old code waited for the blanking period of the picture; now it goes on
    #     - in the blanking period when 2 ticks of 4096 have passed (as before),
    #     - outside of it when 5 ticks (1.17 pictures) have passed.
    rom.replace(0x08C36D58,
                "0123a0e3b630d2e1a00053e32c00003a011c82e2bc30d1e1b8609fe5b000d6e1000043e00008a0e1020850e32400003a",
                words(0xE3A02301,                         # mov   r2,#0x04000000
                      0xE1D210B6,                         # ldrh  r1,[r2,#6]       line of the picture
                      0xE2822C01,                         # add   r2,r2,#0x100
                      0xE1D230BC,                         # ldrh  r3,[r2,#12]      timer 3
                      0xE59F60C0,                         # ldr   r6,=time of the last letter
                      0xE1D600B0,                         # ldrh  r0,[r6]
                      0xE0430000,                         # sub   r0,r3,r0
                      0xE35100A0,                         # cmp   r1,#160
                      0x23A01802,                         # movcs r1,#2<<16
                      0x33A01805,                         # movcc r1,#5<<16
                      0xE1510800,                         # cmp   r1,r0,lsl #16
                      0x8A000024))                        # bhi   not yet
