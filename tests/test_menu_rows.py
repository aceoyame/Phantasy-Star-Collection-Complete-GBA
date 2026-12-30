"""Phantasy Star I and II: the row Talk in the game's own menu.  It is there with Script: Generations and not with Original; II has NEI
then, as long as she can be talked to.  The other rows still do what they did, and nothing of the longer window stays on the screen."""
import numpy

from psc import games
from psc.console import SAVE_MEMORY

PORTABLE = True                               # the portable version can do this, too


def set_script(console, bits):
    console.write(SAVE_MEMORY + 0x3FB0, bytes((*b"GEN\x01", bits, bits ^ 0xA5)))


def same(one, other, area=None, share=0.03):
    """Are the two pictures the same there, but for a few dots (somebody walks)?"""
    a, b = (numpy.asarray(picture.convert("RGB").crop(area) if area else picture.convert("RGB")).astype(int) for picture in (one, other))
    return (abs(a - b).max(axis=2) > 8).mean() < share


class Second:
    """Phantasy Star II: ITEM, STATE, TECH, STRNG, EQP"""
    LAST_ROW, CHOSEN, PEOPLE_OUT, NEI_STATE = 0xE033, 0xDE50, 0xC600, 0xC7E5

    def __init__(self, report, rom_path):
        self.report, self.game = report, games.PhantasyStar2.at_field(rom_path)
        self.console = self.game.console
        self.console.run(60)

    def seen(self):
        """All scenes of Script: Generations have been seen."""
        self.game.set_ram(0xC7F0, b"\xA7" + b"\xff" * 7 + bytes(5) + b"\xff" * 3)

    def rows(self, name, expected):
        """Opens the menu, goes round once and closes it."""
        console, game, report = self.console, self.game, self.report
        console.run(4)
        before = console.screen()
        console.press("B", 4, 60)
        report.equal(game.ram(self.LAST_ROW)[0] + 1, expected, f"II, {name}: rows")
        report.picture_soon(console, f"psii_rows_{name}", [(-40, -32, 64, 80) if console.portable else (0, 0, 80, 72)])
        for _ in range(expected):
            console.press("DOWN", 3, 12)
        report.equal(game.ram(self.CHOSEN)[0], 0, f"II, {name}: once round")
        console.press("B", 4, 60)
        report.check(game.can_walk(), f"II, {name}: the field is back")
        if not console.portable:
            report.check(same(before, console.screen(), (0, 0, 80, 72), 0.06), f"II, {name}: nothing of the window is left")

    def others(self):
        """The five rows of the game open what they opened before, with the sixth below them."""
        states = []
        for bits in (0, 2):
            set_script(self.console, bits)
            for row in range(5):
                self.console.restore(self.field)
                set_script(self.console, bits)
                self.seen()
                self.console.press("B", 4, 60)
                for _ in range(row):
                    self.console.press("DOWN", 3, 12)
                self.console.press("A", 4, 60)
                states.append(self.game.ram(0xDE54, 2))
                for _ in range(6):
                    self.console.press("B", 4, 40)
        self.report.equal(states[5:], states[:5], "II: the rows of the game")

    def run(self):
        game, console = self.game, self.console
        self.field = console.state()
        set_script(console, 0)
        self.rows("original", 5)
        console.restore(self.field)
        set_script(console, 2)
        self.seen()
        console.run(30)
        self.rows("talk", 6)
        self.others()


class First:
    """Phantasy Star I: Stats, Magic, Items, Search, Save, Options"""
    LAST_ROW, CHOSEN, PART = 0xC26E, 0xC26B, 0xC202

    def __init__(self, report, rom_path):
        self.report, self.game = report, games.PhantasyStar1.at_field(rom_path)
        self.console = self.game.console

    def seen(self):
        self.console.write(0x02015ADC + 0xC3E0 - 0xC000, bytes((0xA7, *[0xFF] * 7)))

    def rows(self, name, expected):
        console, game, report = self.console, self.game, self.report
        console.press("A", 5, 240)
        report.equal(game.ram(self.LAST_ROW)[0] + 1, expected, f"I, {name}: rows")
        report.picture_soon(console, f"psi_rows_{name}")
        first = console.screen()
        console.press("A", 5, 60)                             # Stats, and back
        console.press("B", 5, 60)
        report.check(same(first, console.screen()), f"I, {name}: the menu is whole again after Stats")
        for _ in range(expected):
            console.press("DOWN", 4, 12)
        report.equal(game.ram(self.CHOSEN)[0], 0, f"I, {name}: once round")
        console.press("B", 5, 240)
        report.equal(game.ram(self.PART), b"\x09", f"I, {name}: the map is back")

    def windows(self):
        """The window that asks who takes the place of the lower rows: nothing of the longer menu may stay under it."""
        console, start, pictures = self.console, self.console.state(), []
        for bits in (0, 1):
            console.restore(start)
            set_script(console, bits)
            self.seen()
            for who in (0, 1):                                # Alisa and Myau
                console.write(0x02015ADC + 0x0400 + 16 * who, b"\1")
                console.write(0x02015ADC + 0x0405 + 16 * who, b"\1")
            console.write(0x02015ADC + 0x04F0, b"\1")
            console.press("A", 5, 240)
            console.press("A", 5, 90)
            pictures.append(console.screen())
            console.press("B", 5, 90)
            console.press("B", 5, 240)
            self.report.equal(self.game.ram(self.PART), b"\x09", "I, who: the map is back")
        self.report.check(same(*pictures, (0, 66, 240, 160)) and same(*pictures, (72, 0, 240, 160)),
                          "I, who: nothing of the menu stays under the window")
        console.restore(start)

    def run(self):
        console, game = self.console, self.game
        self.windows()
        set_script(console, 0)
        self.rows("original", 6)
        set_script(console, 1)
        self.seen()
        self.rows("talk", 7)
        # the option is changed behind Options: then the menu closes with it, and has the other length the next time
        for bits, rows, name in ((1, 7, "on"), (0, 6, "off")):
            set_script(console, 1 - bits)
            game.open_menu()
            console.press("UP", 4, 14)                        # Script is the last row
            console.press("A", 4, 30)
            console.press("B", 5, 240)
            self.report.equal(game.ram(self.PART), b"\x09", f"I, turned {name}: the map is back")
            self.seen()
            self.rows(f"turned_{name}", rows)


def run(report, rom_path):
    if "original-scripts" in rom_path:
        return
    Second(report, rom_path).run()
    First(report, rom_path).run()
