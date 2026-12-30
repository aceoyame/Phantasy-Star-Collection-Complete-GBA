"""Phantasy Star III: repairs of the options Escapipe (MAP WARP), rewards, TUNNELS and NAMES.

What each option does and how it was checked: docs/OPTIONS.md.  The assembler files explain themselves.
"""
import os

from rompatch import assemble, words

HERE = os.path.dirname(os.path.abspath(__file__))

# Empty places for the new pieces: zeros between older routines of the option code.
ROOM_A_END = 0x0920FE00                       # room A: 0920FD20 to 0920FDFF
ROOM_B_END = 0x09210400                       # room B: 09210100 to 092103FF


def hook(rom, source, jump_section, jump_at, old, new_section, new_at, room_end):
    """A short jump in the original code, and the new routine in an empty place."""
    parts = assemble(os.path.join(HERE, source), {jump_section: jump_at, new_section: new_at})
    length = len(parts[jump_section])
    rom.replace(jump_at, bytes.fromhex(old)[:length], parts[jump_section])
    rom.place(new_at, parts[new_section], room_end)


def apply(rom):
    # MAP WARP and FIXES: where the Escapipe works
    hook(rom, "psiii_escapipe.s", ".jump", 0x08476A60, "3eb5eef73ffd002814d0417a00290fd1", ".new", 0x0920FD20, ROOM_A_END)

    # EXPERIENCE and MESETA
    hook(rom, "psiii_rewards.s", ".jump2", 0x0846548C, "eeb59c6b00f028f8002811d007003a79", ".new2", 0x09210100, ROOM_B_END)

    # TUNNELS: the way out of the restored tunnels, and which worlds have been reached
    hook(rom, "psiii_tunnels.s", ".jump3", 0x08089E54, "20480788204b1f80", ".new3", 0x09210190, ROOM_B_END)
    # The arrival point at the Draconia end of the Terminus tunnel (1504,976) lies inside the cave mouth and would send the
    # party straight back in.  One step further out, (1536,976), also belongs to the stored position of the picture.
    rom.replace(0x09386694, "060008008e00d003e005", "060008008e00d0030006")

    # a new generation forgets the way out of the old one's dungeon
    parts = assemble(os.path.join(HERE, "psiii_new_generation.s"), {".new4": 0x09210260})
    rom.place(0x09210260, parts[".new4"], ROOM_B_END)
    rom.replace(0x084655B4, words(0x09272100), words(0x09210260 | 1))

    # NAMES: texts, battle window, and two lines that go another way
    hook(rom, "psiii_names_text.s", ".jump5", 0x0944A574, "080050e1", ".new5", 0x09210290, ROOM_B_END)
    hook(rom, "psiii_names_battle.s", ".jump6", 0x0905D830, "064eb54206d0064e", ".new6", 0x092102D8, ROOM_B_END)
    lines = assemble(os.path.join(HERE, "psiii_names_lines.s"),
                     {".jump7": 0x080E6E54, ".jump8": 0x080D0944, ".new7": 0x0920FD78, ".new8": 0x09210360})
    rom.replace(0x080E6E54, "056a2e780670681e", lines[".jump7"])         # the opening scroll
    rom.place(0x0920FD78, lines[".new7"], ROOM_A_END)
    rom.replace(0x080D0944, "0948486280200002", lines[".jump8"])         # the first marriage
    rom.place(0x09210360, lines[".new8"], ROOM_B_END)
    repair_sound_buffer(rom)
    restore_optional_headgear(rom)


def repair_sound_buffer(rom):
    """III-05: relocate PSIII DirectSound A DMA1 buffer from 0x03000840 to 0x02035A00.

    Same root cause as II-02: the 704-byte (2 x 352) buffer at 0x03000840..0x03000AFF ends
    directly against a live struct at 0x03000B00..0x03000B13 holding ROM pointers, so DMA1
    prefetched those pointers as signed 8-bit PCM on game load (~0.82 ms click, peak 22,434).
    Moving both halves (0x03000840 -> 0x02035A00, 0x030009A0 -> 0x02035B60) leaves 320 bytes
    of zero guard padding in 0x02035CC0..0x02035DFF.
    """
    import struct
    old0, new0 = struct.pack("<I", 0x03000840), struct.pack("<I", 0x02035A00)
    old1, new1 = struct.pack("<I", 0x030009A0), struct.pack("<I", 0x02035B60)
    for ptr in (0x0839519C, 0x083951BC, 0x08486518):
        rom.replace(ptr, old0, new0)
    rom.replace(0x0848651C, old1, new1)


def restore_optional_headgear(rom):
    """III-01: add two existing unsold items to free CUT-only shelves.
    Landen armor (shop 0): lower-priced headgear; Hazatak equipment (shop 9):
    higher-priced headgear. Owner authorized progression-based placement.
    The inherited GBA shop selector has separate reverse-order stock tables
    for CUT and CUT+SNOW; leave both CUT-off tables unmodified.
    """
    for end in (0x09045977, 0x090458AF):
        rom.replace(end - (0 * 5 + 4), bytes([0xFF]), bytes([0x51]))
        rom.replace(end - (9 * 5 + 4), bytes([0xFF]), bytes([0x5F]))
