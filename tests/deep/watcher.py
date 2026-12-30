"""watcher.py - an emulator that notes what a program should not do.  Import this before psc: it chooses the core.

    import watcher
    from psc import games
    game = games.PhantasyStar4.at_field(ROM); watcher.start(game.console, ROM, BASE)
    ... play ...
    watcher.show(game.console)

It notes (all with the address of the instruction):
    accesses        reads and writes where nothing is, odd addresses, jumps out of the program, words in the save memory, forced blank
    lost registers  a function returned, and r4 to r11 are not what they were.  The programs that were translated from the Z80 and the
                    68000 do so on purpose, some routines of the games' own as well; IV and everything in C must not.
                    That is how r9 for r10 in window/battle.s was found (tests/test_psiv_colour_fade.py).
    shared memory   this build's code reads what the game's code has written, or the other way round, outside of the games' own memory:
                    either an agreement or two that use the same place by mistake
    stack           the lowest place
"""
import ctypes
import os
import struct

HERE = os.path.dirname(os.path.abspath(__file__))
CORE = os.path.join(HERE, "..", "emulator", "vbam_deep.so")
os.environ["PSC_VBAM_CORE"] = CORE

KINDS = {1: "read", 2: "write", 3: "mirror", 4: "odd", 5: "jump", 6: "blank", 7: "save memory, wide", 8: "sprites, byte"}
TRANSLATED = ((0x11A3000, 0x124F000), (0x1250000, 0x1270000))           # places in the ROM of translated Z80 and 68000 programs
LIMIT = 4096


def _records(function, layout):
    size = struct.calcsize(layout)
    buffer = ctypes.create_string_buffer(size * LIMIT)
    count = function(buffer)                              # fills the buffer
    return sorted(struct.iter_unpack(layout, buffer.raw[:size * count]))


def own_code(rom_path, base_path):
    """One byte for each 16 bytes of the ROM: 1 = this build put it there."""
    with open(rom_path, "rb") as file:
        rom = file.read()
    with open(base_path, "rb") as file:
        base = file.read().ljust(len(rom), b"\0")
    return bytes(rom[at:at + 16] != base[at:at + 16] and not any(first <= at < last for first, last in TRANSLATED)
                 for at in range(0, len(rom), 16))


def start(console, rom_path, base_path=None):
    console._core.x_reset()
    console._core.x_abi(1)
    if base_path:
        console._core.x_shadow(own_code(rom_path, base_path))


def accesses(console):
    """(instruction, address, times, kind)"""
    return _records(console._core.x_entries, "<IIIi")


def lost_registers(console):
    """(function, returns to, registers as bits, times, first one, before, after)"""
    return _records(console._core.x_abi_bad, "<7I")


def shared_memory(console):
    """(address, who wrote it, who read it, times)"""
    return _records(console._core.x_crossed, "<4I")


def lowest_stack(console):
    where = ctypes.c_uint32()
    console._core.x_stack.restype = ctypes.c_uint32
    return console._core.x_stack(ctypes.byref(where)), where.value


def show(console, most=60):
    for instruction, address, times, kind in accesses(console)[:most]:
        print(f"{KINDS[kind]:18} by {instruction:08X} at {address:08X}  {times} times")
    for function, back, registers, times, first, before, after in lost_registers(console)[:most]:
        names = "+".join(f"r{n}" for n in range(4, 12) if registers >> n & 1)
        print(f"lost registers     in {function:08X}, back at {back:08X}: {names}, r{first} {before:08X} -> {after:08X}  {times} times")
    for address, writer, reader, times in shared_memory(console)[:most]:
        print(f"shared memory      at {address:08X}: written by {writer:08X}, read by {reader:08X}  {times} times")
    print("lowest stack       %08X at %08X" % lowest_stack(console))
