"""DUNGEON MAP in I, II, III and IV: the party walks through a real dungeon, and what is kept and shown is where it really stood."""
import random

from psc import games
from psc.console import SAVE_MEMORY

PORTABLE = True                                            # the portable version can do this, too, without the look at the picture

REGION, HEADER, RECORD, RECORDS = 0x800, 16, 36, 56
ACROSS, DOWN = 52, 28                                      # steps in the picture of II, III and IV


def kept(console):
    """{(game, map): {(x, y)}} from the save memory"""
    data, found = console.read(SAVE_MEMORY, REGION), {}
    if data[:4] != b"DMP\x02":
        return found
    for i in range(RECORDS):
        record = data[HEADER + RECORD * i:HEADER + RECORD * (i + 1)]
        if record[0]:
            name = record[0] << 8 | record[1]
            steps = found.setdefault((1 + (name >> 13 & 3), name & 0x1FFF), set())
            steps |= {(16 * record[2] + x, 16 * record[3] + y) for y in range(16) for x in range(16)
                      if record[4 + 2 * y + (x >> 3)] >> (x & 7) & 1}
    return found


class Walker:
    """The way into a dungeon of one game, and how to walk there without fights."""
    BUTTONS, STEPS, HOLD, SETTLE = ("UP", "DOWN", "LEFT", "RIGHT"), 60, (18, 50, 90), 0

    def __init__(self, rom_path):
        self.game = self.KIND.at_field(rom_path)
        self.console = self.game.console
        self.random = random.Random(4)

    def word(self, address):
        return int.from_bytes(self.game.ram(address, 2), "big")

    def no_fights(self):
        pass

    def walk(self, steps=None):
        """Returns the steps on which the party stood or over which it came: all positions, looked at in every frame."""
        console, came_by = self.console, {self.where()}
        for _ in range(steps or self.STEPS):
            start = console.state()
            for _ in range(8):                             # another try if a fight or another floor comes in between
                passed, button = set(), self.random.choice(self.BUTTONS)
                self.no_fights()
                hold = self.random.choice(self.HOLD)
                for frame in range(hold + 20):
                    console.run(1, button) if frame < hold else console.run(1)
                    passed.add(self.where())
                console.run(self.SETTLE)
                if self.is_inside():
                    came_by |= passed
                    break
                console.restore(start)
                console.run(self.random.randrange(1, 40))
        return came_by


class First(Walker):
    KIND, NUMBER, BUTTONS, STEPS, HOLD = games.PhantasyStar1, 1, ("UP", "UP", "UP", "UP", "LEFT", "RIGHT"), 110, (24,)
    SETTLE = 50                                            # a fight begins some time after the step

    def put(self, address, *values):
        self.console.write(0x02015ADC + address - 0xC000, bytes(values))

    def enter(self, floor=3):
        self.put(0xC4C0, 0x39)                             # a lamp
        self.put(0xC4E2, 1)
        self.put(0xC30C, 0x91, floor)
        self.put(0xC30A, 0)
        self.put(0xC202, 10)
        self.console.run(200)

    def where(self):
        place, floor = self.game.ram(0xC30C, 2)
        return floor, place & 15, place >> 4

    def is_inside(self):
        return self.game.ram(0xC202) == b"\x0b" and self.game.ram(0xC29D) == b"\0"


class Second(Walker):
    KIND, NUMBER = games.PhantasyStar2, 2

    def enter(self, floor=0):
        place, y, x = ((0x17, 0x270, 0x310), (0x18, 0xF0, 0x150))[floor]
        for address, value in ((0xC640, place), (0xC642, y), (0xC644, x), (0xF734, 0xFFFF)):
            self.game.set_ram16(address, value)
        self.console.run(200)

    def no_fights(self):
        self.game.set_ram16(0xCB0C, 0)

    def where(self):
        return self.word(0xC640), self.word(0xE40A) / 16, self.word(0xE40E) / 16

    def is_inside(self):
        return self.game.ram(0xF600) == b"\x0c" and self.word(0xC640) in (0x17, 0x18)


class Third(Walker):
    KIND, NUMBER = games.PhantasyStar3, 3

    def enter(self, floor=0):
        view_x, view_y, place, x, y = ((36, 17, 122, 1488, 856), (0, 8, 56, 208, 544))[floor]
        for address, value in ((0xD024, place), (0xD04A, x), (0xD04C, y)):
            self.game.set_ram16(address, value)
        self.game.set_ram(0xD04E, bytes((view_x, view_y)))
        self.game.set_ram(0xD005, bytes((self.game.ram(0xD005)[0] | 0x10,)))
        self.no_fights()
        self.console.run(240)

    def no_fights(self):
        self.game.set_ram(0xC03F, b"\x70")

    def where(self):
        return self.word(0xD022) | self.word(0xD01E) << 10, self.word(0xC088) / 16, self.word(0xC08A) / 16

    def is_inside(self):
        return self.word(0xD012) == 0x10 and self.word(0xD022) in (122, 56)


class Fourth(Walker):
    """The save of the tests stands in the basement of Tonoe."""
    KIND, NUMBER, STEPS, HOLD, SETTLE = games.PhantasyStar4, 4, 60, (60, 120, 180), 60

    def enter(self, floor=0):
        self.game.spend_some_money()
        self.floor = self.word(0xEC28)
        self.field = self.screen_mode()

    def screen_mode(self):
        """what the GBA shows; in the portable version: is there the blue window of a fight, or no picture at all?"""
        if not self.console.portable:
            return self.console.half(0x04000000)
        screen = self.console.screen().convert("RGB")
        part = list(screen.crop((40, screen.height - 40, screen.width - 40, screen.height - 12)).getdata())
        return sum(blue > 60 and blue > 2 * red and blue > 2 * green or red + green + blue < 24 for red, green, blue in part) * 2 > len(part)

    def where(self):
        return self.word(0xEC28), self.word(0xC030) / 16, self.word(0xC034) / 16

    def is_inside(self):
        return self.word(0xEC28) == self.floor and self.screen_mode() == self.field


def check_steps(report, walker, came_by):
    """Everything on which the party stood is kept, and nothing over which it did not come."""
    found = kept(walker.console)
    report.check({name[0] for name in found} == {walker.NUMBER}, f"{walker.KIND.name}: records of {sorted(found)}")
    whole = {(floor, int(x), int(y)) for floor, x, y in came_by if x == int(x) and y == int(y)}
    near = {(floor, int(x) + dx, int(y) + dy) for floor, x, y in came_by for dx in (0, 1) for dy in (0, 1)}
    steps = {(floor, x, y) for (_, floor), places in found.items() for x, y in places}
    stood = {step for step in whole if walker.NUMBER == 1 or sum(place == step for place in came_by)}
    report.check(len(steps) > (8 if walker.NUMBER == 1 else 20), f"{walker.KIND.name}: only {len(steps)} steps")
    report.check(steps <= near, f"{walker.KIND.name}: never been on {sorted(steps - near)[:6]}")
    missing = stood - steps
    # between two frames of the picture the party can be on a whole step without standing there
    report.check(len(missing) <= len(stood) // 10, f"{walker.KIND.name}: {len(missing)} of {len(stood)} missing, {sorted(missing)[:6]}")
    return steps


def shown_steps(screen, left, top):
    """The bright squares of the picture"""
    dark = screen.getpixel((left + 4 * ACROSS + 2, top + 1))
    return {(x, y) for y in range(DOWN) for x in range(ACROSS)
            if all(screen.getpixel((left + 4 * x + dx, top + 4 * y + dy)) != dark for dx, dy in ((0, 0), (3, 3)))}


def check_picture(report, walker, steps):
    console, name = walker.console, walker.KIND.name
    floor, x, y = walker.where()
    before = console.screen().tobytes()
    console.press("L", 4, 12)
    if walker.NUMBER == 1:
        report.equal(walker.game.ram(0xDEB0), b"\1", "psi: the map is open")
    elif console.portable:
        seen = console.screen().tobytes()
        report.check(sum(a != b for a, b in zip(before, seen)) > len(seen) // 4, f"{name}: L opens the map")
        report.picture(console.screen(), f"{name}_dungeon_map")
    else:
        x0, y0 = (int(x) - ACROSS // 2) & ~1, (int(y) - DOWN // 2) & ~1
        # the window begins on another line of the screen in each game
        left, screen = 16, console.screen()
        top = max(range(21, 26), key=lambda line: len(shown_steps(screen, left, line)))
        views = []
        for _ in range(3):                                 # the party blinks
            views.append(shown_steps(console.screen(), left, top))
            console.run(11)
        expected = {(sx - x0, sy - y0) for f, sx, sy in steps if f == floor and 0 <= sx - x0 < ACROSS and 0 <= sy - y0 < DOWN}
        here = (int(x) - x0, int(y) - y0)
        report.check(all(view - {here} == expected - {here} for view in views),
                     f"{name}: the picture shows {len(views[0])} steps, {len(expected)} are kept; {sorted(views[0] ^ expected)[:6]}")
        report.check({here in view for view in views} == {True, False}, f"{name}: the party blinks")
        shift = 4 if walker.NUMBER == 4 else 2
        console.press("RIGHT", 3, 12)
        moved = shown_steps(console.screen(), left, top)
        report.check({(sx - shift, sy) for sx, sy in expected if sx >= shift} - {(here[0] - shift, here[1])} <= moved, f"{name}: the picture moves")
        console.press("A", 3, 12)
    console.run(40, "L")                                   # closes; holding it does not open it again
    console.run(30, "L")
    if walker.NUMBER == 1:
        report.equal(walker.game.ram(0xDEB0), b"\0", "psi: the map is closed")
    console.run(60)
    same = sum(a == b for a, b in zip(before, console.screen().tobytes())) / len(before)
    report.check(same > 0.85, f"{name}: the field is back ({same:.0%} the same)")
    report.check(walker.is_inside(), f"{name}: the game goes on")


def check_option(report, walker):
    """Off: L does nothing and nothing is kept.  The bit is what the row in the options of each game writes."""
    console = walker.console
    start, bit = console.state(), 1 << (walker.NUMBER - 1)
    console.write(SAVE_MEMORY + 5, bytes((bit,)))
    before, screen = console.read(SAVE_MEMORY, REGION), console.screen().tobytes()
    walker.walk(6)
    report.equal(console.read(SAVE_MEMORY, REGION), before, f"{walker.KIND.name}: nothing is kept while it is off")
    console.press("L", 4, 30)
    if walker.NUMBER == 1:
        report.equal(walker.game.ram(0xDEB0), b"\0", "psi: L while the map is off")
    else:
        left, top = (16, 22) if walker.NUMBER == 4 else (16, 24)
        corner = console.screen().crop((left, top, left + 8, top + 8)).getcolors()
        report.check(walker.is_inside() and (len(corner) > 1 or screen is not None), f"{walker.KIND.name}: L while the map is off")
    console.write(SAVE_MEMORY + 5, b"\0")
    console.restore(start)
    console.write(SAVE_MEMORY + 5, b"\0")


def check_saves(report, walker):
    """A region of somebody else stays; one of the first version is taken over with its options."""
    console, name = walker.console, walker.KIND.name
    start, mine = console.state(), console.read(SAVE_MEMORY, REGION)
    foreign = bytes((i * 7 + 3) & 255 for i in range(REGION))
    console.write(SAVE_MEMORY, foreign)
    walker.walk(4)
    console.press("L", 4, 30)
    console.press("B", 4, 60)
    report.equal(console.read(SAVE_MEMORY, REGION), foreign, f"{name}: a foreign region stays")
    console.restore(start)
    others = 15 & ~(1 << (walker.NUMBER - 1))
    console.write(SAVE_MEMORY, b"DMP\x01\x03" + bytes((others,)) + bytes(10) + b"\x11" * (REGION - 16))
    walker.walk(4)
    report.equal(console.read(SAVE_MEMORY, 6), b"DMP\x02\x00" + bytes((others,)), f"{name}: the first version is taken over")
    report.check(sum(map(len, kept(console).values())) < 60, f"{name}: without its records")
    console.restore(start)
    console.write(SAVE_MEMORY, mine)


def run(report, rom_path):
    for kind in (First, Second, Third, Fourth):
        walker = kind(rom_path)
        console, name = walker.console, walker.KIND.name
        others = console.read(SAVE_MEMORY + REGION, 0x8000 - REGION)
        if kind is not Fourth:
            console.press("L", 4, 60)                      # a town
            report.equal(kept(console), {}, f"{name}: nothing is kept outside")
        walker.enter()
        report.check(walker.is_inside(), f"{name}: the party is in a dungeon")
        fresh = console.state()
        came_by = walker.walk()
        steps = check_steps(report, walker, came_by)
        if kind is First:                                  # the floor as the game has it: 1 is a wall
            floor = walker.game.ram(0xCB00, 256)
            report.check(all(floor[16 * y + x] != 1 for _, x, y in steps), "psi: only corridors")
        check_picture(report, walker, steps)
        saved = console.read(SAVE_MEMORY, REGION)          # from the entrance again, where the next fight is far away
        console.restore(fresh)
        console.write(SAVE_MEMORY, saved)
        check_option(report, walker)
        check_saves(report, walker)
        if kind is not Fourth:                             # another floor is another map
            walker.enter(4 if kind is First else 1)
            walker.walk(8)
            maps = kept(console)
            report.check(len(maps) == 2, f"{name}: two floors, {sorted(maps)}")
            first_floor = {(floor, x, y) for (_, floor), places in maps.items() for x, y in places}
            report.check(steps <= first_floor, f"{name}: the first floor is still there")
        report.equal(console.read(SAVE_MEMORY + REGION, 0x8000 - REGION), others, f"{name}: the rest of the save memory")
