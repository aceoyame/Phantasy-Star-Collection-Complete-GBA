"""Phantasy Star II, SCRIPT: GENERATIONS: the row in the options, L, the tasks for those at home, and that nothing at all is different
while the option is ORIGINAL.  The talks themselves: test_generations_pack.py."""
import os
import re

from psc import games
from psc.console import SAVE_MEMORY

PORTABLE = True                               # the portable version can do this, too

INGAME = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "source", "ingame")
NOTE, SEEN, TASK, BATTLES, EXPERIENCE = 0xC7F0, 0xC7F1, 0xC7F8, 0xC7F9, 0xC7FA
ALL_FLAGS = (0x05, 0x15, 0x16, 0x22, 0x2D, 0x2F, 0x31, 0x33, 0x36, 0x37, 0x3E, 0x0A, 0x43, 0x44)
# the flags that are set in each part of the story, see gen2_stage()
STAGES = [(), (0x05,), (0x05, 0x15), (0x05, 0x15, 0x22), (0x05, 0x15, 0x22, 0x16)]
STAGES += [STAGES[4] + (0x37,), STAGES[4] + (0x37, 0x36), STAGES[4] + (0x37, 0x36, 0x2D, 0x2F, 0x31, 0x33)]
STAGES += [STAGES[7] + (0x3E,), STAGES[7] + (0x3E, 0x0A), STAGES[7] + (0x3E, 0x0A, 0x43), STAGES[7] + (0x3E, 0x0A, 0x43, 0x44)]


class Story:
    def __init__(self, report, rom_path):
        self.is_production = games.build_kind(rom_path) == "P"
        self.report = report
        self.game = games.PhantasyStar2.at_field(rom_path)
        self.console = self.game.console
        with open(os.path.join(INGAME, "ps2_places.h"), encoding="utf-8") as header:
            rows = re.findall(r'"[^"]+", (0x\w+), (0x\w+), (0x\w+)', header.read())
        self.arrivals = {int(number, 16): (int(y, 16), int(x, 16)) for number, y, x in rows}

    def set_script(self, is_new):
        bits = 2 if is_new else 0
        self.console.write(SAVE_MEMORY + 0x3FB0, bytes((*b"GEN\x01", bits, bits ^ 0xA5)))

    def set_moment(self, stage, party, seen=b"\xff" * 7):
        """This part of the story with these people; seen: the talks that were heard."""
        for flag in ALL_FLAGS:
            self.game.set_ram(0xC700 + flag, (flag in STAGES[stage],))
        self.game.set_ram(0xC7E0, bytes((0, 0, 0xFF, 0xFF, 7, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0)))      # Nei has nothing to say
        self.game.set_ram(NOTE, b"\xA7" + seen + bytes(8))
        self.game.set_ram16(0xC600, len(party) - 1)
        for number, who in enumerate(party):
            self.game.set_ram16(0xC608 + 2 * number, who)
            self.game.set_ram16(0xC002 + 64 * who, 50)

    def go(self, place, wait=200):
        y, x = self.arrivals[place]
        for address, value in ((0xC640, place), (0xC642, y), (0xC644, x), (0xF734, 0xFFFF)):
            self.game.set_ram16(address, value)
        self.console.run(wait)

    def scene_is_running(self):
        if self.console.portable:
            return self.console.screen().crop((0, 0, 320, 32)).getbbox() is None
        return self.console.half(0x04000000) & 0x0F00 == 0x0100

    def watch(self, picture=None):
        """Turns pages until the field is back.  Returns how many there were."""
        pages = 0
        while self.scene_is_running() and pages < 20:
            self.console.run(230)                             # until the page is written
            if picture:
                picture(pages)
            pages += 1
            self.console.press("A", 3, 60)
        self.console.run(40)
        return pages


# ---- those who stay at home ----


def go_home(story):
    """Into the house at the start, and through the greeting to the question "without any changes?"."""
    console = story.console
    console.press("UP", 30, 70)
    for _ in range(3):
        console.press("A", 4, 70)
    console.run(150)


def go_out(console):
    """Yes, no changes: out of the house again."""
    console.press("A", 4, 150)
    console.press("A", 4, 300)


def check_home(story):
    report, game, console = story.report, story.game, story.console
    start = console.state()

    def prepare(task, battles, script=True):
        console.restore(start)
        story.set_script(script)
        story.set_moment(6, (0, 2, 3, 5))
        game.set_ram16(0xC604, 7)                             # everybody has joined
        game.set_ram16(0xC606, 7)
        for who in range(8):
            game.set_ram16(0xC002 + 64 * who, 0 if who == 1 else 50)
        game.set_ram(TASK, (task, battles, 0, 0, 0))
        game.set_ram(0xC627, bytes(25))
        console.run(30)

    # Hugh, Kain and Shir are at home.  Hugh and Kain know about armor, and Shir helps.
    for battles, thing in ((0, 0), (14, 0), (15, 0x49), (30, 0x4B), (53, 0x30), (75, 0x35), (105, 0x3A)):
        prepare(1, battles)
        go_home(story)
        go_out(console)
        if thing:
            report.picture(console.screen(), f"psii_gen_made_{thing:02x}", areas=[(0, 128, 240, 160)])
            console.press("A", 4, 60)
        report.equal(game.ram(0xC627, 3), bytes((bool(thing), thing, 0)), f"made in {battles} battles")
        report.equal(game.ram(BATTLES), bytes((0 if thing else battles,)), f"battles after {battles}")
        report.check(game.can_walk(), "the field is back")

    # a battle counts, and a full baggage room keeps the work for later
    prepare(1, 200)
    game.set_ram(0xC627, bytes((24, *[0x11] * 24)))
    go_home(story)
    go_out(console)
    console.press("A", 4, 60)
    report.equal(game.ram(0xC627, 1) + game.ram(BATTLES), b"\x18\xc8", "a full baggage room")

    # training: half of what the hero has learned
    prepare(2, 5)
    before = game.ram(0xC100, 64)                             # Hugh
    game.set_ram(0xC00C, (4000).to_bytes(4, "big"))
    go_home(story)
    go_out(console)
    report.picture(console.screen(), "psii_gen_trained", areas=[(0, 128, 240, 160)])
    for _ in range(3):
        console.press("A", 4, 60)
    hugh = game.ram(0xC100, 64)
    report.equal(hugh[0x0C:0x10], (2000 + int.from_bytes(before[0x0C:0x10], "big")).to_bytes(4, "big"), "Hugh's experience")
    report.check(hugh[0x0B] > before[0x0B] and hugh[0x05] > before[0x05], f"Hugh's level is {hugh[0x0B]}, HP {hugh[0x05]}")
    report.equal(game.ram(EXPERIENCE, 3), (4000).to_bytes(3, "big"), "the hero's experience is remembered")
    game.compare(report, "after the training", 0xC000, 0x200)

    # regroup: another task
    prepare(1, 100)
    go_home(story)
    console.press("DOWN", 4, 70)
    for button, wait in (("A", 220), ("A", 130), ("DOWN", 70), ("A", 220), ("A", 70), ("DOWN", 20)):
        console.press(button, 4, wait)
    report.picture(console.screen(), "psii_gen_tasks", areas=[(0, 128, 240, 160)])
    console.press("A", 4, 60)
    report.equal(game.ram(TASK, 2), b"\2\0", "they train from now on")
    console.restore(start)


def check_battles(story):
    """Battles are counted while somebody has a task."""
    report, game, console = story.report, story.game, story.console
    start = console.state()
    for script, count in ((True, 1), (False, 0)):
        console.restore(start)
        story.set_script(script)
        story.set_moment(1, (0, 1))
        game.set_ram(TASK, (1, 0))
        for who in (0, 1):
            game.set_ram16(0xC002 + 64 * who, 300)
            game.set_ram16(0xC01C + 64 * who, 900)
        console.run(20)
        game.set_ram16(0xCB00, 1)                             # the first group of enemies
        game.set_ram(0xF600, (0x14,))
        for _ in range(60):
            console.press("A", 4, 60)
            if game.can_walk():
                break
        report.check(game.can_walk(), "the battle ends")
        console.run(240)
        report.equal(game.ram(BATTLES), bytes((count,)), "battles")
    console.restore(start)


def check_original(story):
    """With ORIGINAL nothing speaks, nothing is counted, and the game's lines are its own."""
    report, game, console = story.report, story.game, story.console
    start = console.state()
    for script, first_word in ((False, "ORIGINAL"), (True, "GENERATIONS")):
        console.restore(start)
        story.set_script(script)
        story.set_moment(0, (0, 1))
        game.set_ram(NOTE, bytes(16) if not script else b"\xA7" + b"\xff" * 7 + bytes(8))
        console.run(100)
        console.press("L", 6, 100)
        if script:                                            # how many talks Nei has had, then the goal
            console.press("A", 4, 100)
        report.equal(story.scene_is_running(), script, f"{first_word}: L")
        if script:
            story.watch()
        else:
            report.equal(game.ram(NOTE, 16), bytes(16), "nothing is noted")
        for number in () if script else (0x1105, 0x1107, 0x1810):    # the game's own lines
            game.set_ram16(0xDE10, 0x1C)
            game.set_ram16(0xCD00, number)
            console.run(60)
            report.data(f"{first_word}, line {number:04X}", game.text().encode())
            console.restore(start)
            story.set_script(script)
            story.set_moment(0, (0, 1))
            console.run(20)

    # the row in the options
    console.restore(start)
    story.set_script(False)
    game.open_menu()
    if games.build_kind(game.rom_path) != "P":                # START opens the options at once if there is nothing else to choose
        console.press("A", 3, 30)                             # the first row of the list: OPTIONS
    for _ in range(2):                                        # SCRIPT and DUNGEON MAP are the last ones
        console.press("UP", 3, 10)
    report.picture(console.screen(), "psii_gen_option", areas=[(24, 8, 224, 96), (0, 128, 240, 160)])
    console.press("RIGHT", 3, 10)
    report.equal(console.read(SAVE_MEMORY + 0x3FB0, 6), b"GEN\x01\x02\xa7", "the option is kept")
    console.press("LEFT", 3, 10)
    report.equal(console.read(SAVE_MEMORY + 0x3FB0, 6), b"GEN\x01\x00\xa5", "and changes back")
    console.restore(start)


def run(report, rom_path):
    story = Story(report, rom_path)
    check_original(story)
    check_home(story)
    check_battles(story)
