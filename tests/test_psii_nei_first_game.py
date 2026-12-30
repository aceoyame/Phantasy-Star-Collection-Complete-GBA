"""Phantasy Star II: Nei can be saved in a first game.  No New Game Plus, no debug tool, nothing finished; with ORIGINAL and with
GENERATIONS: the 19 talks, the fight together, the Clone Labs, and she is back in the party."""
from psc import games
from psc.console import SAVE_MEMORY
from test_psii_nei import Route

PLACES = (0x04, 0x00, 0x05, 0x1A, 0x06, 0x1B, 0x07, 0x08, 0x09, 0x33, 0x20, 0x13, 0x36)
CLIMATROL, PASEO, MOTA = 0x3D, 0x04, 0x00
NEI_REFUSES, LAB_HELLO, LAB_CLONE = 0x1822, 0x408, 0x401  # texts of the game, see ps2_nei.c
STATE, BEFORE, TOGETHER, LAB, WAKING, ALIVE = 0xC7E5, 0, 1, 2, 3, 4
FIELD, BATTLE, NEIFIRST_HP, NEI_HP = b"\x0c", b"\x14", 0xC202, 0xC042

PORTABLE = True                               # the portable version can do this, too


class FirstGame(Route):
    def __init__(self, report, rom_path):
        super().__init__(report, rom_path)
        self.game = games.PhantasyStar2.at_field(rom_path)     # without the note of a finished game that Route needs for the tools
        self.console = self.game.console
        self.game.set_ram(0xC7E2, bytes(3))

    def picture(self, name, areas=()):
        """The pictures of these scenes are those of test_psii_nei.py."""

    def data(self, *_):
        pass

    def state(self):
        return self.game.ram(STATE)[0]

    def say(self, number):
        """The game begins this text."""
        self.game.set_ram16(0xDE10, 0x1C)
        self.game.set_ram16(0xCD00, number)
        self.console.run(120)

    def read_until(self, is_done, rounds):
        for _ in range(rounds):
            if is_done():
                return True
            self.console.press("A", 4, 50)
        return is_done()

    def strengthen(self, enemy=False):
        for who in range(8):
            self.game.set_ram16(0xC002 + 64 * who, 900)
        if enemy and self.game.ram16(NEIFIRST_HP) > 1:
            self.game.set_ram16(NEIFIRST_HP, 1)


def play(report, rom_path, script):
    word = "GENERATIONS" if script else "ORIGINAL"
    route = FirstGame(report, rom_path)
    game, console = route.game, route.console
    route.report = type("Quiet", (), {"check": report.check, "equal": report.equal, "data": lambda *_: None, "picture": lambda *_, **__: None})()
    console.write(SAVE_MEMORY + 0x3FB0, bytes((*b"GEN\x01", 2 * script, 2 * script ^ 0xA5)))
    if script:                                            # its own talks have been heard; otherwise they come first
        game.set_ram(0xC7F0, b"\xA7" + b"\xff" * 7 + bytes(5) + b"\xff" * 3)
    report.check(game.ram(0xC7E0) != b"N" and not game.ram(0xC7E8)[0] & 1, f"{word}: this is a first game, and no tool has opened the way")

    if not script:                                        # at home, before the others are chosen, she says who is missing
        start = console.state()
        game.set_ram(0xC7E2, b"\1")
        game.set_ram16(0xC604, 3)                         # Rudo and Amy are there, and were introduced
        game.set_ram16(0xC606, 3)
        console.run(30)
        console.press("UP", 30, 70)                       # into the house
        for button, wait in (("A", 70), ("A", 70), ("A", 220), ("DOWN", 70), ("A", 220), ("A", 130), ("DOWN", 70), ("A", 220)):
            console.press(button, 4, wait)
        report.picture(console.screen(), "psii_nei_wish", areas=[(0, 128, 240, 160)])
        console.restore(start)

    for place in PLACES:
        route.travel(place, party=(0, 1))
        route.talk(f"{word}, talk in {place:02X}")
    for who in range(2, 8):
        route.travel(PASEO + who % 2, party=(0, 1, who))
        route.talk(f"{word}, talk with {who}")
    report.equal(game.ram(0xC7E2, 3), b"\xff\xff\x07", f"{word}: all 19 talks")

    route.travel(CLIMATROL, party=(0, 1, 2, 3))
    route.strengthen()
    route.say(NEI_REFUSES)
    report.check(route.read_until(lambda: game.ram(0xF600) == BATTLE, 40) and route.state() == TOGETHER, f"{word}: they fight together")
    for _ in range(60):
        if game.ram(0xF600) != BATTLE:
            break
        route.strengthen(enemy=True)
        for _ in range(5):
            console.press("A", 4, 50)
    report.check(route.read_until(lambda: route.state() == LAB, 40), f"{word}: she falls, and the labs keep her")
    report.equal(game.ram(NEI_HP, 2), bytes(2), f"{word}: Nei's HP")
    home = lambda: game.ram(0xC640, 2) == bytes((0, PASEO)) and game.ram(0xC7E8)[0] & 8 and game.can_walk()  # noqa: E731
    report.check(route.read_until(home, 200), f"{word}: Climatrol is over, the party is in Paseo")
    report.check(1 not in game.ram(0xC608, 8)[1:2 * game.ram16(0xC600) + 2:2], f"{word}: she is not in the party")
    report.equal(route.state(), LAB, f"{word}: she still sleeps")

    route.travel(MOTA, party=(0, 2, 3))
    console.run(120)
    report.equal(route.state(), WAKING, f"{word}: some way from there she begins to wake")
    report.check(route.read_until(lambda: game.ram(0xC7E8)[0] & 16, 12), f"{word}: the Clone Labs call")
    console.press("A", 4, 60)
    route.travel(PASEO, party=(0, 2, 3))
    route.say(LAB_CLONE)
    report.check(route.read_until(lambda: route.state() == ALIVE, 80), f"{word}: she is back")
    report.check(route.read_until(lambda: game.can_walk(), 40), f"{word}: the field is back")
    report.check(game.ram16(NEI_HP) > 0 and 1 in game.ram(0xC608, 8)[1:2 * game.ram16(0xC600) + 2:2], f"{word}: Nei walks with them again")


def run(report, rom_path):
    for script in (0, 1):
        play(report, rom_path, script)
