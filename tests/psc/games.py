"""games.py - how the tests start each game of the collection and where its memory is.

Every class plays from power-on to the first moment in which the hero can walk, with the buttons only.  Because that takes
some seconds, the machine's state is kept in tests/cache and used again as long as the ROM and this file do not change.
"""
import hashlib
import os
import string

from . import console
from .console import SAVE_MEMORY, SAVE_SIZE, Console, core_path

HERE = os.path.dirname(os.path.abspath(__file__))
CACHE = os.path.join(HERE, "..", "cache")
SAVES = os.path.join(HERE, "..", "saves")

FINISHED_MARK = 0x3FA0          # place in the save memory, see ingame/clear.h


def empty_save():
    return bytearray(b"\xff" * SAVE_SIZE)


def with_finished_mark(save, bits):
    """The same save memory, with the note that these games (bits of clear.h) have been finished once."""
    save = bytearray(save)
    save[FINISHED_MARK:FINISHED_MARK + 6] = b"CLR\x01" + bytes([bits, bits ^ 0xA5]) if bits else b"\xff" * 6
    return save


def build_kind(rom_path):
    """'T' for a test build, 'P' for a production build (see ingame/build_kind.h)."""
    with open(rom_path, "rb") as rom_file:
        rom_file.seek(0xB81160)
        code = rom_file.read(0xF000)
    kinds = [code[i - 1:i].decode() for i in range(1, len(code)) if code[i:i + 3] == b"PSC" and code[i - 1] in b"TP"]
    if len(kinds) != 1:
        raise ValueError("this ROM does not say which kind of build it is")
    return kinds[0]


class Game:
    name = ""
    finished_bit = 0

    def __init__(self, rom_path, save=None):
        self.rom_path = rom_path
        self.console = Console(rom_path, save)

    @classmethod
    def at_field(cls, rom_path, save=None):
        """The game at the first moment in which the hero can walk.  save: the 32 KB of save memory at power-on."""
        save = bytes(save if save is not None else empty_save())
        with open(rom_path, "rb") as rom_file, open(core_path(), "rb") as core_file, open(__file__, "rb") as this_file:
            key = hashlib.sha256(rom_file.read() + core_file.read() + save + this_file.read() + cls.name.encode() +
                                 (b"" if console.power_on_noise is None else b"noise %d" % console.power_on_noise)).hexdigest()[:24]
        path = os.path.join(CACHE, key + ".state")
        game = cls(rom_path, save)
        if not os.path.exists(path):
            game.play_to_field()
            os.makedirs(CACHE, exist_ok=True)
            with open(f"{path}.{os.getpid()}", "wb") as state_file:                  # other tests may look for it at the same moment
                state_file.write(game.console.save_memory() + game.console.state())
            os.replace(state_file.name, path)
            game = cls(rom_path, save)                    # the first time goes on like every other time
        with open(path, "rb") as state_file:
            saved_memory, state = state_file.read(SAVE_SIZE), state_file.read()
        game.console.run(5)
        game.console.restore(state)
        game.console.write(SAVE_MEMORY, saved_memory)
        game.console.run(2)
        return game

    def play_to_field(self):
        raise NotImplementedError

    def ram(self, address, length=1):
        """Work RAM by the addresses of the original machine, in the original order of the bytes."""
        raise NotImplementedError

    def set_finished(self, finished):
        """Notes in the save memory that this game has been finished, or that none has."""
        mark = with_finished_mark(empty_save(), self.finished_bit if finished else 0)
        self.console.write(SAVE_MEMORY + FINISHED_MARK, mark[FINISHED_MARK:FINISHED_MARK + 6])

    def choose_in_launcher(self, row, second_row=None):
        """Power-on, launcher, game number row; the games behind "more games" have a row of their own there."""
        console = self.console
        console.run(400)
        console.press("START", 10, 200)
        for _ in range(row):
            console.press("DOWN", 6, 60)
        console.press("A", 6, 200)
        if second_row is not None:
            for _ in range(second_row):
                console.press("DOWN", 6, 40)
            console.press("A", 6, 200)


class EightBitGame(Game):
    """The games from Master System and Game Gear.  Their work RAM C000-DFFF lies at 02015ADC."""

    def ram(self, address, length=1):
        return self.console.read(0x02015ADC + address - 0xC000, length)


class PhantasyStar1(EightBitGame):
    name, finished_bit = "psi", 1

    @staticmethod
    def strong_save(slot, save=None):
        """Save memory with a finished party in this slot (1 to 7): levels 30, 28, 27, 25 and things of all kinds."""
        if save is None:                                 # the game erases save memory without its own header
            with open(os.path.join(SAVES, "psi_saves.sav"), "rb") as save_file:
                save = save_file.read()
        save = bytearray(save)
        start = 0x4000 + 0x400 * slot                    # a copy of C300 to C6FF
        save[start:start + 0x400] = bytes(0x400)
        save[0x4200 + slot] = 1

        def put(address, data):
            save[start + address - 0xC300:start + address - 0xC300 + len(data)] = bytes(data)

        worn = ((0x0E, 0x17, 0x1F), (0x0A, 0x14, 0x1D), (0x0F, 0x17, 0x20), (0x04, 0x18, 0x00))
        for who, level in enumerate((30, 28, 27, 25)):
            put(0xC400 + 16 * who, (1, 100, 40, 0x34 + who, 0x12, level, 200, 60, 90, 90) + worn[who] + (0, 3, 2))
        put(0xC4E0, (54321).to_bytes(2, "little"))
        put(0xC4F0, (3,))
        things = (0x0C, 0x1F, 0x24, 0x24, 0x21, 0x33, 0x29, 0x0F)
        put(0xC4C0, things)
        put(0xC4E2, (len(things),))
        return save

    def play_to_field(self):
        console = self.console
        self.choose_in_launcher(0)
        console.run(360)
        console.press("START", 8, 150)
        console.press("A", 6, 150)
        for _ in range(75):                                      # the prologue
            console.press("A", 5, 60)
            if self.ram(0xC202) == b"\x09" and self.ram(0xC400) == b"\x01":
                break
        console.run(120)

    def open_menu(self):
        """The game's own menu, there the last row: Options."""
        self.console.press("A", 5, 240)
        for _ in range(5):
            self.console.press("DOWN", 4, 12)
        self.console.press("A", 5, 60)

    def open_talk(self):
        """The same menu, its last row with Script: Generations: Talk."""
        self.console.press("A", 5, 240)
        self.console.press("UP", 4, 12)
        self.console.press("A", 5, 60)


class SixteenBitGame(Game):
    """The games from the Mega Drive; ram() takes the addresses of its processor, of which only the last four digits count.

    The GBA version of PSII and PSIII keeps the work RAM upside down: the byte of FF0000+a is at 0200FFFF-a.  In the portable version
    it is at 02000288 as 16 bit numbers, so two neighbouring bytes have changed places."""

    # Addresses that compare() leaves out: they count time, or hold places in the cartridge, which are different in the original.
    NOT_COMPARED = ()

    def compare(self, report, name, start, length, ignore=()):
        """Compares a part of the work RAM with the expected data."""
        return report.data(name, self.ram(start, length), start, self.NOT_COMPARED + tuple(ignore))

    def ram(self, address, length=1):
        address &= 0xFFFF
        if not self.console.portable:
            return self.console.read(0x02010000 - address - length, length)[::-1]
        start, end = address & ~1, (address + length + 1) & ~1
        words = self.console.read(0x02000288 + start, end - start)
        return bytes(words[at ^ 1] for at in range(address - start, address - start + length))

    def cartridge(self, address, length):
        """Only in the portable version: the image that the original program reads, with the changes of the collection."""
        words = self.console.read(0x10000000 + (address & ~1), length + (address & 1) + 1 & ~1)
        return bytes(words[at ^ 1] for at in range(address & 1, (address & 1) + length))

    def set_ram(self, address, data):
        address &= 0xFFFF
        if not self.console.portable:
            self.console.write(0x02010000 - address - len(data), bytes(data)[::-1])
            return
        for at, value in enumerate(data):
            self.console.write(0x02000288 + (address + at ^ 1), bytes([value]))

    def ram16(self, address):
        return int.from_bytes(self.ram(address, 2), "big")

    def set_ram16(self, address, value):
        self.set_ram(address, value.to_bytes(2, "big"))


class PhantasyStar2(SixteenBitGame):
    name, finished_bit = "psii", 2
    PEOPLE_AREA = 0xC000, 0x400
    NOT_COMPARED = (0xC603, 0xC69E, 0xC69F)              # the last two are the random number

    def play_to_field(self):
        console = self.console
        self.choose_in_launcher(1)
        console.run(700)
        for button, wait in (("START", 60), ("A", 100), ("START", 60), ("A", 300)):      # title, new game
            console.press(button, 8, wait)
        console.press("A", 6, 200)
        console.press("A", 6, 60)                                # the name is "A", then END
        for button in ("DOWN", "DOWN", "DOWN", "RIGHT", "RIGHT"):
            console.press(button, 4, 20)
        for _ in range(80):                                      # the prologue
            self.quiet_nei()
            console.press("A", 6, 120)
            if self.can_walk():
                break
        console.run(60)

    def quiet_nei(self):
        """Nei has said all that she wanted to say, or she would speak up in the middle of every test."""
        self.set_ram(0xC7E2, b"\xff\xff\x07")
        self.set_ram(0xC7E9, b"\x03")

    TABLES_STATE = 0x0203C900                             # 0: the game writes its tables again (ingame/ps2_things.c)

    def write_tables(self):
        self.console.write(self.TABLES_STATE, bytes(4))
        self.console.run(5)

    def set_options(self, experience=0, meseta=0, enemies=0, cut=0, fixes=0, names=0):
        """Writes the record of ingame/options.c."""
        record = [ord("P"), ord("2"), ord("O"), 2, experience, meseta, enemies, cut, fixes]
        check = 0x5A
        for byte in record:
            check = (check * 31 + byte) & 255
        self.console.write(SAVE_MEMORY + 0x3FC0, bytes((*record, check, names, names ^ 0xA5)))

    def things(self):
        """The table of the 128 things that the running game uses, 16 bytes for each of them."""
        return self.cartridge(0x12D68, 0x800) if self.console.portable else self.console.read(0x0203C000, 0x800)[::-1]

    def shops(self):
        """The things on the shelves of the 25 shops, 6 bytes for each shop."""
        return self.cartridge(0x1160E, 150) if self.console.portable else self.console.read(0x0203C86A, 150)[::-1]

    LETTERS = " 0123456789" + string.ascii_uppercase + string.ascii_lowercase + ",.;\"?!'-"
    PEOPLE_NAMES = 0xC660                                 # four letters for each of the eight

    def text(self):
        """What the people say at the moment.  A new page is '|', the pictures of long names are '#'."""
        text = ""
        for code in self.ram(0xCD40, 0x200):
            if code in (0xC4, 0xC5):                          # the end
                break
            text += self.LETTERS[code] if code < len(self.LETTERS) else {0xC1: "\n", 0xC2: "", 0xC3: "|"}.get(code, "#")
        return text.replace("\n\n", "\n").replace("|\n", "|")      # the game writes the end of a line twice

    def names(self):
        """How the eight people are called."""
        codes = self.ram(self.PEOPLE_NAMES, 32)
        return ["".join(self.LETTERS[code] for code in codes[i:i + 4] if code != 0xC4) for i in range(0, 32, 4)]

    def call(self, who, name):
        """Gives somebody another name, as the player does at the beginning."""
        codes = bytes(self.LETTERS.index(letter) for letter in name).ljust(4, b"\xC4")
        self.set_ram(self.PEOPLE_NAMES + 4 * who, codes)
        letters = bytes(0x27 + ord(letter) - ord("A") for letter in name).ljust(4, b"\0")    # as the windows show them
        self.set_ram(0xC03C + 0x40 * who, letters)

    def can_walk(self):
        """No window, no text, no event, and the game is in its field routine."""
        busy = (0xDE70, 0xDE10, 0xDE54, 0xCD10, 0xDE58, 0xF750)
        return not any(self.ram16(address) for address in busy) and self.ram(0xF600) == b"\x0C"

    def open_menu(self):
        """OPTIONS, NEW GAME PLUS if it is possible, DEBUG if it is open"""
        self.console.press("START", 6, 60)

    def open_talk(self, wait=90):
        """The game's own menu, its last row: TALK with Script: Generations."""
        self.console.press("B", 4, 40)
        self.console.press("UP", 3, 12)
        self.console.press("A", 3, wait)


class PhantasyStar3(SixteenBitGame):
    name, finished_bit = "psiii", 4
    PEOPLE_AREA = 0xC000, 0x380
    PEOPLE = tuple(0xC080 + 0x80 * person for person in range(5))
    NOT_COMPARED = (tuple(person + field for person in PEOPLE for field in (0x06, 0x07, 0x11, 0x12, 0x55, 0x56, 0x59, 0x5A)) +
                    (0xC006, 0xC007, 0xC03F, 0xC306, 0xC307, 0xC346, 0xC347, 0xD036, 0xD037, 0xD038, 0xD039))

    def play_to_field(self):
        console = self.console
        self.choose_in_launcher(2)
        console.run(1000)
        for step in range(120):
            console.press("START" if step < 3 else "A", 6, 120)
            hero_is_there = self.ram(0xC080)[0] & 0x80
            if step > 8 and self.ram(0xD284) == b"\xFF" and hero_is_there:
                break
        console.run(90)

    def open_menu(self):
        self.console.press("START", 6, 60)

    def set_options(self, experience=0, meseta=0, enemies=0, cut=0, fixes=0, warp=0, snow=0, tunnels=0, names=0):
        """Writes the record of ingame/options.c."""
        record = [ord("P"), ord("3"), ord("O"), 1, experience, meseta, enemies, cut, fixes, warp, snow, tunnels]
        check = 0x5A
        for byte in record:
            check = (check * 31 + byte) & 255
        self.console.write(SAVE_MEMORY + 0x3FD0, bytes((*record, check, names, names ^ 0xA5)))

    def go_to(self, place, x, y, view=(0, 0), wait=150):
        """Asks the game for another map; view = the upper left corner of the picture."""
        for address, value in ((0xD024, place), (0xD04A, x), (0xD04C, y)):
            self.set_ram16(address, value)
        self.set_ram(0xD04E, view)
        self.set_ram(0xD005, (self.ram(0xD005)[0] | 0x10,))
        self.console.run(wait)

    def set_bag(self, person, *things):
        """The things of one of the five, none of them worn."""
        self.set_ram16(0xDE80 + 0x20 * person, 2 * len(things))
        for number, thing in enumerate(things):
            self.set_ram16(0xDE82 + 0x20 * person + 2 * number, thing << 4)


class PhantasyStar4(SixteenBitGame):
    name, finished_bit = "psiv", 8

    # The two ROMs show the field a little differently, therefore only the windows are compared.
    HELP_WINDOW = (8, 116, 232, 159)

    @property
    def OPTIONS_WINDOW(self):
        return (16, 2, 224, 115) if self.console.portable else (24, 12, 168, 109)

    @staticmethod
    def list_window(rows):
        """The window of ps4_ui.c with so many visible rows."""
        return (16, 2, 224, 31 + 14 * rows)

    def ram(self, address, length=1):
        if self.console.portable:
            return super().ram(address, length)
        return self.console.read(0x02000000 + (address & 0xFFFF), length)

    def set_ram(self, address, data):
        if self.console.portable:
            super().set_ram(address, data)
        else:
            self.console.write(0x02000000 + (address & 0xFFFF), bytes(data))

    def set_options(self, fixes=0, experience=0, meseta=0, enemies=1, cut=0, names=0, warp=0):
        """Writes the record of ingame/options.c; ENEMIES 1 is NORMAL."""
        record = [ord("P"), ord("4"), ord("O"), 2, fixes, experience, meseta, enemies, cut, names, 0, warp]
        check = 0x5A
        for byte in record:
            check = (check * 31 + byte) & 255
        self.console.write(SAVE_MEMORY + 0x3F80, bytes((*record, check)))

    @staticmethod
    def example_save():
        """A save beside a chest in Tonoe's basement: Chaz at level 1 and one saved game."""
        with open(os.path.join(SAVES, "psiv_level_1.sav"), "rb") as save_file:
            return save_file.read()

    @classmethod
    def at_field(cls, rom_path, save=None):
        return super().at_field(rom_path, cls.example_save() if save is None else save)

    def play_to_field(self):
        """Continues the first save; a new game would begin with a very long story."""
        console = self.console
        console.run(120)
        console.press("START", 10, 90)
        for _ in range(3):
            console.press("DOWN", 1, 50)
        console.press("A", 6, 360)
        for _ in range(4):
            console.press("START", 3, 100)
        console.run(180)

    def warp(self, region, group, row=None):
        """DEBUG > TRAVEL > WARP, and these rows of the lists behind it; row: None if this place has only one part."""
        self.open_menu(row=4)
        for steps in (2, 0, region, group, *(() if row is None else (row,))):
            for _ in range(steps):
                self.console.press("DOWN", 6, 18)             # the GBA needs some frames to draw the list again
            self.console.press("A", 4, 40)

    def spend_some_money(self):
        """Changes the Meseta, so that the save no longer looks like an untouched new game (no New Game Plus offer)."""
        self.set_ram(0xF438, (400).to_bytes(4, "big"))

    def open_menu(self, row=None):
        """START, the menu with SAVE and the collection's own things; with a row (0 SAVE ... 4 DEBUG, 5 OPTIONS) also what is behind it."""
        console = self.console
        console.press("START", 5, 60)
        if row is not None:
            for _ in range(row):
                console.press("DOWN", 4, 14)
            console.press("A", 4, 70)
            if row == 5 and not console.portable:
                console.press("A", 4, 70)  # Game Options in the options selector


class Gaiden(EightBitGame):
    name, finished_bit = "gaiden", 16

    MENU_WINDOW = (40, 40, 200, 88)                      # somebody walks about below it
    HOUSE = (40, 8, 200, 84)                             # the upper part of the first town, for the same reason

    SAVE_START, SAVE_LENGTH = 0x6100, 0xE6               # three saves, each a copy of C4F7 to C5DC

    @classmethod
    def strong_save(cls, rom_path, slot, heroes=(1, 2, 5), levels=(25, 24, 22), save=None):
        """Save memory with a party of three in this slot (0 to 2), with legendary weapons and things of the story."""
        if save is None:                                 # the collection erases this part without its mark at 7F10
            save = empty_save()
            save[0x6000:0x7000] = bytes(0x1000)
            save[0x7F10:0x7F15] = b"GGSV\x01"
        save = bytearray(save)
        with open(rom_path, "rb") as rom_file:
            rom_file.seek(0x1EF2D50 + 0x4000 + 0x3AC9)
            mark = rom_file.read(11)                     # the game writes these letters into every save
        block = bytearray(cls.SAVE_LENGTH)
        block[2:13] = mark
        worn = ((0x2F, 0x3E, 0x4C), (0x2B, 0x3B, 0x00), (0x2D, 0x3D, 0x4B))
        for place, (who, level) in enumerate(zip(heroes, levels)):
            record = 0xC52E + 0x1D * place - 0xC4F7
            block[record:record + 9] = bytes((who, 0, level)) + (3000 + place).to_bytes(2, "little") + bytes((100, 100, 50, 50))
            block[record + 0x11:record + 0x17] = bytes(worn[place]) + bytes((0x0F + place, 1, 0x80))
        block[0x94:0x96] = (40000).to_bytes(2, "little")  # Meseta
        for thing, count in {0x51: 9, 0x52: 7, 0x2E: 1, 0x40: 1, 0x55: 3, 0x65: 1, 0x66: 1}.items():
            block[0x96 + thing - 0x1E] = count
        block[0] = sum(block[1:]) & 255
        start = cls.SAVE_START + cls.SAVE_LENGTH * slot
        save[start:start + cls.SAVE_LENGTH] = block
        return save

    def play_to_first_heroes(self):
        """Up to the first moment in which both heroes are there; an offer of New Game Plus opens now."""
        console = self.console
        self.choose_in_launcher(4, 1)
        console.run(360)
        for button in ("START", "START", "A"):
            console.press(button, 8, 200)
        for _ in range(260):
            console.press("A", 5, 60)
            if self.ram(0xC52E) == b"\x01" and self.ram(0xC54B) == b"\x02":
                break
        console.run(300)

    def play_to_field(self):
        console = self.console
        self.choose_in_launcher(4, 1)
        console.run(360)
        for button in ("START", "START", "A", "A", "A", "A"):
            console.press(button, 8, 200)
        for _ in range(260):                                     # the prologue
            console.press("A", 4, 26)
            if self.ram(0xC4F6) == b"\x28":
                break
        console.run(40)
        for _ in range(3):
            console.press("B", 4, 50)

    def open_menu(self):
        self.console.press("START", 5, 80)


class PhantasyStarAdventure(EightBitGame):
    """The Game Gear game of 1992: commands and pictures, no walking about."""
    name = "psa"

    def play_to_field(self):
        """A name of one letter, then the first room."""
        console = self.console
        self.choose_in_launcher(4, 0)
        console.run(600)
        for _ in range(3):
            console.press("START", 8, 150)
        for button in ("A", *("RIGHT",) * 7, *("DOWN",) * 6, "A"):              # A, then the last letter: end
            console.press(button, 5, 20)
        console.run(200)


class TextAdventure(Game):
    """One of the eight text adventures of PSII.  Work RAM of the 68000 at 02000288, 16 bit numbers ready to read."""

    NAMES = ("Anne", "Rudger", "Kinds", "Shilka", "Amia", "Huey", "Eusis", "Nei")
    OBJECTS = (136, 122, 142, 140, 136, 152, 109, 127)   # rooms, fixed things, items and people of each game
    NUMBERS = (0xBF94, 0xC00C, 0xC00E, 0xC010, 0xC01C, 0xC02A, 0xC034, 0xC046, 0xC04A)      # see save_records.h
    SAVES, SAVES_END = 0x7400, 0x7F00                    # their part of the save memory

    def __init__(self, rom_path, number, save=None):
        super().__init__(rom_path, save)
        self.number = number
        self.name = "adventure_" + self.NAMES[number].lower()

    def ram16(self, offset):
        return self.console.half(0x02000288 + offset)

    def open_from_launcher(self):
        """The row PSII TEXT ADVENTURES, there this game.  Returns when its button is pressed."""
        console = self.console
        console.run(400)
        console.press("START", 10, 200)
        for _ in range(4):
            console.press("DOWN", 6, 40)
        console.press("A", 6, 200)
        for _ in range(self.number + 2):
            console.press("DOWN", 6, 40)
        console.press("A", 6, 0)

    def play_to_instructions(self):
        """Through the title to HOW TO PLAY; the save menu offers CONTINUE there if there is a save."""
        console = self.console
        self.open_from_launcher()
        for _ in range(1700):
            if self.ram16(0xFFC0) == 4 and self.ram16(0xFF92) > 20:
                break
            console.run()
        console.press("START", 6, 0)
        for _ in range(900):
            if self.ram16(0xFFC0) == 12 and self.ram16(0xFFC2) == 1 and self.ram16(0xFFAC) >= 0x40:
                break
            console.run()
        console.run(30)

    def waits_for_command(self):
        text_address = (self.ram16(0xFFB0) & 255) << 16 | self.ram16(0xFFB2)
        return (self.ram16(0xFFC0) == 12 and self.ram16(0xFFC2) == 3 and self.ram16(0xFFAC) == 0x40
                and not text_address and not self.ram16(0xBF50) and not self.ram16(0xC014))

    def read_on(self, rounds=3500):
        """Turns the pages of the text until the game waits for a command.  A is only pressed when a page is complete."""
        console = self.console
        for _ in range(rounds):
            if self.waits_for_command():
                console.run(6)
                if self.waits_for_command():
                    return True
            elif self._page_is_complete():
                console.press("A", 4, 8)
            else:
                console.run(4)
        return False

    def _page_is_complete(self):
        def text():
            return [self.ram16(offset) for offset in (0xFFC2, 0xFFAC, 0xBF50, 0xBF96, 0xFFB0, 0xFFB2, 0xFFB6, 0xC182, 0xC186)]

        before = text()
        if self.ram16(0xFFC0) != 12 or before[0] not in (3, 11, 13) or before[1] != 0x40:
            return False
        for _ in range(5 if before[0] == 3 else 30):     # nothing moves any more
            self.console.run(4)
            if text() != before:
                return False
        return not self.waits_for_command()

    def save_window_is_open(self):
        """The window has 160 x 64 pixels in the middle of the screen, dark blue with a bright frame two pixels inside."""
        screen = self.console.screen()
        left, top = (screen.width - 160) // 2, (screen.height - 64) // 2
        dark, bright, dark_again = (screen.getpixel((left + 80, top + y)) for y in (1, 2, 3))
        return dark == dark_again and dark[2] > 2 * dark[0] and bright[2] > 200 and bright[2] > bright[0]

    def story(self):
        """What a save has to bring back: the table of objects and the numbers beside it."""
        rows = []
        for number in range(1, self.OBJECTS[self.number] + 1):
            fields = [self.ram16(0xAC00 + 26 * number + 2 * field) for field in range(13)]
            if fields[1] < 3:
                fields[8] = min(fields[8], 1)            # the games only ask whether this counter is 0
            rows.append(tuple(fields))
        return rows, [self.ram16(offset) for offset in self.NUMBERS]


ALL_GAMES = (PhantasyStar1, PhantasyStar2, PhantasyStar3, PhantasyStar4, Gaiden)
