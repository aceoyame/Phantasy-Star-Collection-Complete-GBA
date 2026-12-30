"""Silence while an adventure loads."""
from rompatch import words

START = 0x09208000
LENGTH = 0x1000


def apply(rom):
    """Until R9 the adventures began with a loud high tone.

    When the next piece of music is not ready, as while a game loads, the sound interrupt plays a block of zeros.  Later the
    place of these zeros, 09213700, was used for a table of the FM engine, and the table was played.  The silence now comes
    from zeros inside an old table of the first FM engine.  Nothing may ever be stored there; check() looks at it.
    """
    check(rom)
    rom.replace(0x086E2E08, words(0x09213700), words(START))

    # Until the FM engine takes over (mark 50433182 in 020260F0), the interrupt still ran the block list of the time before:
    # 16 blocks of 512 bytes, over memory that the FM engine was filling already.  That gave a click every quarter of a
    # second and a scrap of the first notes ahead of the music.  Both channels get silence there: same instructions, same
    # time, other addresses.
    rom.replace(0x0925AE10, words(0xE0830480), words(0xE59F0018))       # add r0,r3,r0,lsl #9  ->  ldr r0,=START
    rom.replace(0x0925AE20, words(0xE0830000), words(0xE1A00003))       # add r0,r3,r0         ->  mov r0,r3
    rom.replace(0x0925AE30, words(0xFC010100), words(START))            # the constant of the first one


def check(rom):
    if any(rom.read(START, LENGTH)):
        raise ValueError("something was stored on the silence block of the text adventures")
