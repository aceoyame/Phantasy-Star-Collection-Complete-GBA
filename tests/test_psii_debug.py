"""Phantasy Star II: every entry of the debug menu, and what it changes in the memory of the game."""
from psc import games

PORTABLE = True                               # the portable version can do this, too

RAM_START, RAM_LENGTH = 0xC000, 0x800         # people, things, story: everything the game saves
ROWS_PER_PAGE = 14                            # in the long lists
DEBUG_ROW = 1                                 # OPTIONS, DEBUG
INFO, WARP, ENEMY, ITEM, RESTORE, RANDOM_BATTLE, LEVELS, PARTY, BOSS, FLAGS, NEI, SOUND, FINISHED = range(13)


class Tools:
    """Opens the entries of the menu, always from the same moment."""

    def __init__(self, report, rom_path):
        self.report = report
        self.game = games.PhantasyStar2.at_field(rom_path)
        if games.build_kind(rom_path) == "P":
            self.game.set_finished(True)  # Unlock these tools through the production clear record.
        self.console = self.game.console
        self.give_everybody()
        self.start = self.console.state()

    def give_everybody(self):
        """A party of four with levels, so that the entries have something to work with."""
        for address, value in ((0xC600, 3), (0xC608, 0), (0xC60A, 1), (0xC60C, 2), (0xC60E, 3), (0xC604, 5)):
            self.game.set_ram16(address, value)
        for who in range(8):
            for field, value in ((0x00, 1), (0x02, 1), (0x04, 200), (0x06, 0), (0x08, 90)):
                self.game.set_ram16(0xC000 + 64 * who + field, value)

    def open(self, row):
        self.console.restore(self.start)
        self.game.open_menu()
        self.choose(DEBUG_ROW)
        self.choose(row, wait=30)

    def choose(self, row, wait=20):
        for _ in range(row):
            self.console.press("DOWN", 3, 6)
        self.console.press("A", 3, wait)

    def choose_in_long_list(self, row, wait=20):
        for _ in range(row // ROWS_PER_PAGE):
            self.console.press("RIGHT", 3, 6)
        for _ in range(row % ROWS_PER_PAGE):
            self.console.press("DOWN", 3, 6)
        self.console.press("A", 3, wait)

    def compare(self, name):
        self.game.compare(self.report, name, RAM_START, RAM_LENGTH)

    def picture(self, name):
        self.report.picture(self.console.screen(), "psii_" + name)

    def pages(self, name, count):
        """Pictures of all pages of a long list."""
        for page in range((count + ROWS_PER_PAGE - 1) // ROWS_PER_PAGE):
            self.picture(f"{name}_{page + 1:02}")
            self.console.press("RIGHT", 3, 8)


def run(report, rom_path):
    tools = Tools(report, rom_path)
    game, console = tools.game, tools.console

    tools.open(INFO)
    tools.picture("info")

    tools.open(WARP)
    tools.pages("places", 101)
    for row in range(101):                                # the list opens at the place where the hero is: Paseo, row 2
        tools.open(WARP)
        console.press("LEFT", 3, 6)
        for _ in range(2):
            console.press("LEFT", 3, 6)
        tools.choose_in_long_list(row, wait=1)
        report.data(f"warp {row}", game.ram(0xC640, 6) + game.ram(0xC652, 2) + game.ram(0xF734, 2), 0xC640)

    tools.open(ENEMY)
    tools.pages("groups", 251)
    for row in (0, 1, 13, 14, 100, 199, 250):
        tools.open(ENEMY)
        tools.choose_in_long_list(row, wait=1)
        report.data(f"group {row}", game.ram(0xCB00, 2) + game.ram(0xF600, 1), 0xCB00)
    for row in range(4):
        tools.open(BOSS)
        tools.choose(row, wait=1)
        report.data(f"boss {row}", game.ram(0xCB00, 2) + game.ram(0xF600, 1), 0xCB00)

    tools.open(ITEM)
    tools.pages("items", 127)
    tools.open(ITEM)
    for person in range(4):                               # the list comes back at the thing that was given last
        console.restore(tools.start)
        game.open_menu()
        tools.choose(DEBUG_ROW)
        tools.choose(ITEM, wait=30)
        tools.choose_in_long_list(17 + 23 * person)
        tools.choose(person)
        tools.picture(f"item_given_{person}")
        console.press("A", 3, 20)
        tools.compare(f"item to person {person}")
    tools.open(ITEM)
    for _ in range(17):                                   # until the bag is full
        console.press("A", 3, 10)
        console.press("A", 3, 10)
        console.press("A", 3, 10)
        tools.choose(0)
    tools.compare("a full bag")

    tools.open(RESTORE)
    tools.picture("restored")
    tools.compare("restored")

    tools.open(RANDOM_BATTLE)
    tools.picture("random_battle_in_town")
    game.set_ram16(0xCB06, 5)
    console.press("A", 3, 20)
    console.press("A", 3, 20)
    report.data("steps", game.ram(0xCB0C, 2), 0xCB0C)

    for level in range(5):
        for best in range(2):
            tools.open(LEVELS)
            for _ in range(2):
                console.press("UP", 3, 6)
            tools.choose(level)
            if not best:
                console.press("UP", 3, 6)
            console.press("A", 3, 20)
            tools.compare(f"level {10 * (level + 1)}, best things {best}")

    tools.open(PARTY)
    tools.picture("party")
    for keys in ("A", "DOWN", "A", "DOWN", "DOWN", "A", "DOWN", "A", "DOWN", "A", "DOWN", "A"):
        console.press(keys, 3, 8)
    tools.picture("party_changed")
    console.press("START", 3, 1)
    tools.compare("another party")

    tools.open(FLAGS)
    tools.pages("flags", 0xC0)
    tools.choose_in_long_list(0x35)
    for keys in ("RIGHT", "RIGHT", "UP", "UP", "UP", "LEFT", "DOWN", "A"):
        console.press(keys, 3, 8)
    tools.compare("a changed flag")

    tools.open(SOUND)
    tools.pages("sounds", 79)

    tools.open(FINISHED)
    report.data("finished mark", console.read(games.SAVE_MEMORY + games.FINISHED_MARK, 6))
