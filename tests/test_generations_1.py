"""Phantasy Star I, Script: Generations: the option, Talk, and that nothing is different while the option is Original.  The
talks themselves: test_generations_pack.py."""

from psc import games
from psc.console import SAVE_MEMORY

PORTABLE = True                               # the portable version can do this, too

RAM = 0x02015ADC - 0xC000
NOTE, SEEN, TALK, PENDING = 0xC3E0, 0xC3E1, 0xDEAD, 0xC3C3
NOTHING_NEW = b"\xFF"                         # in TALK
LETTER, FLOW_MOVER, SHIELD, MANTLE, AXE, FLAME, PRISM, CRYSTAL = 0x37, 0x22, 0x1F, 0x18, 0x0F, 0x2F, 0x30, 0x3C


class Story:
    def __init__(self, report, rom_path):
        self.is_production = games.build_kind(rom_path) == "P"
        self.report = report
        self.game = games.PhantasyStar1.at_field(rom_path)
        self.console = self.game.console

    def set_script(self, is_new):
        bits = 1 if is_new else 0
        self.console.write(SAVE_MEMORY + 0x3FB0, bytes((*b"GEN\x01", bits, bits ^ 0xA5)))

    def put(self, address, *values):
        self.console.write(RAM + address, bytes(values))

    def set_moment(self, stage, people, things=(), flag=0, world=0):
        for who in range(4):
            self.put(0xC400 + 16 * who, who in people)
            self.put(0xC405 + 16 * who, int(who in people))
            self.put(0xC40A + 16 * who, 2, 0x10, 0)
        self.put(0xC4F0, max(people))
        self.put(0xC500, *[0] * 0x19)
        things = list(things)
        if stage >= 13:
            self.put(0xC516, 1)
        if stage == 3:
            things.append(LETTER)
        self.put(0xC504, 7 if stage >= 6 else 1 if stage == 5 else 0)
        if stage >= 6:                                    # great things count from there on
            for thing in (CRYSTAL, PRISM, AXE, MANTLE):
                if 6 + sum(t in things for t in (CRYSTAL, PRISM, AXE, MANTLE)) + 2 * (SHIELD in things) < stage < 13:
                    things.append(thing)
        if flag:
            self.put(0xC500 + flag, 0xFF)
        self.put(0xC4C0, *things, *[0] * (24 - len(things)))
        self.put(0xC4E2, len(things))
        self.put(0xC308, world)

    def is_talking(self):
        return self.game.ram(TALK) != b"\0"

    def watch(self, picture=None):
        pages = 0
        while self.is_talking() and pages < 20:
            if picture:
                picture(pages)
            pages += 1
            self.console.press("A", 6, 40)
        self.console.run(200)
        return pages


def check_original(story):
    """With Original nothing speaks and nothing is noted.  The row Script in the menu changes it, and Talk appears."""
    report, game, console = story.report, story.game, story.console
    start = console.state()

    def step(button):
        console.press(button, 6, 18)

    story.set_script(False)
    story.set_moment(1, (0, 1))
    story.put(NOTE, *[0] * 16)
    console.run(300)
    console.press("L", 6, 200)
    report.check(not story.is_talking() and game.ram(PENDING) == b"\0", "nobody talks")
    report.equal(game.ram(NOTE, 16), bytes(16), "nothing is noted")

    game.open_menu()
    kind = "_production" if story.is_production else ""      # there without the row Debug
    report.picture(console.screen(), "psi_gen_menu_original" + kind)
    step("UP")                                                # the last row
    step("RIGHT")
    report.equal(console.read(SAVE_MEMORY + 0x3FB0, 6), b"GEN\x01\x01\xa4", "the option is kept")
    report.picture(console.screen(), "psi_gen_menu_new" + kind)
    step("A")
    report.equal(console.read(SAVE_MEMORY + 0x3FB0, 6), b"GEN\x01\x00\xa5", "and changes back")
    step("LEFT")
    console.press("B", 6, 60)                                 # the option was changed, so the whole menu closes; on the map what was
    report.equal(game.ram(0xC202), b"\x09", "the map is back")
    console.run(330)                                          # missed begins by itself
    report.equal(game.ram(TALK), b"\1", "what was missed begins")
    report.picture(console.screen(), "psi_gen_talk")
    pages = story.watch()
    report.check(0 < pages < 20 and game.ram(0xC202) == b"\x09", "the talk ends, and the map is back")
    console.restore(start)


def check_alone(story):
    """At the start Alisa has nobody to talk to."""
    game, console = story.game, story.console
    start = console.state()
    story.set_script(True)
    story.set_moment(0, (0,))
    story.put(NOTE, 0xA7, *[0] * 7)
    game.open_talk()
    story.report.picture(console.screen(), "psi_gen_alone")
    story.report.check(0 < story.watch() < 20, "Alisa talks to herself")
    console.restore(start)


def check_nothing(story):
    """Everything was said, and there is no goal: the row says so."""
    game, console = story.game, story.console
    start = console.state()
    story.set_script(True)
    story.set_moment(0, (0,))
    story.put(NOTE, 0xA7, *[0xFF] * 7)
    story.put(0xC309, 0x1F)                                   # nowhere
    game.open_talk()
    if game.ram(TALK) != NOTHING_NEW:                         # a hint for this part of the story
        story.watch()
    else:
        story.report.picture(console.screen(), "psi_gen_nothing_new")
        console.press("A", 6, 60)
        story.report.check(not story.is_talking() and game.ram(0xC202) == b"\x09", "and that is all")
    console.restore(start)


def run(report, rom_path):
    story = Story(report, rom_path)
    check_original(story)
    check_alone(story)
    check_nothing(story)
