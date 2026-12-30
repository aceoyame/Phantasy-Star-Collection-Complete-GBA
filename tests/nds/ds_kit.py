"""The DS program in the place of a GBA, for the tests of the collection.

    use(PROGRAM)            from now on psc.console.Console and the games of psc.games run in the DS program PROGRAM (phantasy_star.nds)

Beside PROGRAM has to lie the file arm9.elf of the same build: it says where the program keeps things.  The console begins with empty caches
and gives outdated lines of them to the program, as a real one does (ds_console.cpp).
"""
import collections
import ctypes
import os
import shutil
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import ds_console                                          # noqa: E402
import psc.console                                         # noqa: E402

ROM_ON_CARD, SAVE_ON_CARD = "/phantasy_star/collection.gba", "/phantasy_star/collection.sav"
WATCH_CACHES, GIVE_OUTDATED = 1, 2
CYCLES_PER_PICTURE = 1120380                               # of the first processor
Counts = collections.namedtuple("Counts", "blocks words traps finds flushes trap_calls")

program, symbols, cards = None, {}, {}


def use(path):
    global program
    program = os.path.abspath(path)
    lines = subprocess.run(["arm-none-eabi-nm", os.path.join(os.path.dirname(program), "arm9.elf")], check=True, capture_output=True, text=True).stdout
    symbols.update({line.split()[2]: int(line.split()[0], 16) for line in lines.splitlines() if len(line.split()) == 3})
    psc.console.MgbaConsole, psc.console.mgba_library = DsConsole, program


def card_with(rom_path):
    """An image of a card with this ROM; made once"""
    key = os.path.abspath(rom_path)
    if key not in cards:
        path = os.path.join(tempfile.gettempdir(), "ds_card_%08x.img" % (hash((key, os.path.getmtime(rom_path))) & 0xFFFFFFFF))
        ds_console.make_card(path, {ROM_ON_CARD: rom_path})
        cards[key] = path
    return cards[key]


class DsConsole(psc.console.Console):
    """Memory has the addresses of the GBA.  Pictures: the 240 x 160 of the game; both() shows both screens."""

    def __init__(self, rom_path, save=None):
        self.portable, self.frames, self.sound = False, 0, None
        self.rom_path = os.path.abspath(rom_path)
        self.folder = tempfile.mkdtemp(prefix="ds_")
        self.card = os.path.join(self.folder, "card.img")
        shutil.copyfile(card_with(rom_path), self.card)
        save_path = os.path.join(self.folder, "save")
        with open(save_path, "wb") as save_file:
            save_file.write(bytes(save) if save is not None else b"\xff" * psc.console.SAVE_SIZE)
        subprocess.run(["mcopy", "-i", self.card, save_path, "::" + SAVE_ON_CARD], check=True)
        library = os.path.join(self.folder, "libds.so")    # a copy for each console, because its variables are static
        shutil.copy(os.path.join(HERE, "libds.so"), library)
        self.ds = ds_console.DS(program, self.card, log=9, library=library)
        self.ds.k.ds_waited_cycles.restype = ctypes.c_uint32
        self.samples = (ctypes.c_int16 * 8192)()           # left and right, 48,000 in a second
        for _ in range(600):
            self.ds.run(1)
            if self.counts().blocks:
                break
        else:
            raise RuntimeError(f"the collection does not start: {self.ds.regs()}")
        self.ds.k.ds_caches(WATCH_CACHES | GIVE_OUTDATED)

    def close(self):
        if getattr(self, "folder", None):
            shutil.rmtree(self.folder, ignore_errors=True)
            self.folder = None

    __del__ = close

    # ---- the program itself ----

    def symbol(self, name):
        return self.ds.word(symbols[name])

    def counts(self):
        """of the translator (source/nds/collection/arm9/Translator.h)"""
        return Counts(*struct.unpack("<6I", self.ds.read(symbols["tr_counts"], 24)))

    def outdated(self):
        """How many outdated words the program got from the caches for instructions and for data, and the last ones: (address, pc, got, right)"""
        report = (ctypes.c_uint32 * (4 + 4 * 256))()
        self.ds.k.ds_cache_report(report)
        instructions, data = report[0], report[1]
        entries = [tuple(report[4 + 4 * i:8 + 4 * i]) for i in range(min(instructions, 128))]
        return instructions, data, entries

    def load(self):
        """How busy the first processor was since the last call, in pictures"""
        waited = self.ds.k.ds_waited_cycles()
        return waited / CYCLES_PER_PICTURE

    def save_on_card(self):
        self.ds.k.ds_flush()
        return subprocess.run(["mtype", "-i", self.card, "::" + SAVE_ON_CARD], check=True, capture_output=True).stdout

    # ---- what the tests want of a console ----

    def run(self, frames=1, buttons="", touch=None):
        for _ in range(frames):
            self.ds.run(1, buttons, touch)
            self.frames += 1
            samples = self.ds.k.ds_sound(self.samples, len(self.samples) // 2)
            if self.sound is not None:
                self.sound.append(bytes(memoryview(self.samples)[:2 * samples]))
            if self.symbol("tr_unknown"):
                raise RuntimeError("the translator stops: %s" % ["%X" % x for x in struct.unpack("<4I", self.ds.read(symbols["tr_unknown"], 16))])

    def press(self, buttons, hold=4, wait=16):
        """A button that is down for a single picture could be missed while something comes from the card."""
        self.run(max(hold, 3), buttons)
        self.run(wait)

    def _place(self, address):
        kind = address >> 24
        if kind == 0x04:
            return symbols["emu_ioRegisters"] + (address & 0x3FF)
        if kind == 0x05:
            return symbols["gShadowPalette"] + (address & 0x3FF)
        if kind == 0x06 and (address & 0x1FFFF) >= 0x10000:
            return 0x06400000 + (address & 0x7FFF)
        if kind == 0x0E:
            return symbols["gSaveData"] + (address & 0x7FFF)
        return address

    def read(self, address, length):
        if address >> 25 == 4:
            with open(self.rom_path, "rb") as rom:
                rom.seek(address & 0x1FFFFFF)
                return rom.read(length)
        return self.ds.read(self._place(address), length)

    def write(self, address, data):
        self.ds.write(self._place(address), bytes(data))

    def screen(self):
        return self.ds.picture(0).crop((8, 16, 248, 176))

    def both(self):
        return self.ds.both()

    def state(self):
        room = ctypes.create_string_buffer(32 << 20)
        length = self.ds.k.ds_state(room, len(room), 1)
        if not length:
            raise RuntimeError("no state")
        return room.raw[:length]

    def restore(self, state):
        if not self.ds.k.ds_state(ctypes.create_string_buffer(state, len(state)), len(state), 0):
            raise RuntimeError("the state was refused")
