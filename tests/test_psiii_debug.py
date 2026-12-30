"""Phantasy Star III: every entry of the debug menu, and what it changes in the memory of the game."""
from psc import games

PORTABLE = True                               # the portable version can do this, too

ROWS_PER_PAGE = 14                            # in the long lists
INFO, WARP, ENEMY, ITEM, RESTORE, RANDOM_BATTLE, LEVELS, PARTY, BOSS, VEHICLE, STORY, SOUND, FINISHED = range(13)
PEOPLE, BAGS, REQUESTS = (0xC040, 0x340), (0xDE80, 0x140), (0xD000, 0x140)
MOVING = (0xC088, 0xC089, 0xC08A, 0xC08B)     # not compared where time passes


class Tools:
    """Opens the entries of the menu, always from the same moment."""

    def __init__(self, report, rom_path):
        self.report = report
        self.game = games.PhantasyStar3.at_field(rom_path)
        if games.build_kind(rom_path) == "P":
            self.game.set_finished(True)  # Unlock these tools through the production clear record.
        self.console = self.game.console
        self.start = self.console.state()

    def open(self, row):
        self.console.restore(self.start)
        self.game.open_menu()
        self.choose(1)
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

    def compare(self, name, *areas, ignore=()):
        for start, length in areas:
            self.game.compare(self.report, f"{name}, {start:X}", start, length, ignore)

    def picture(self, name):
        self.report.picture(self.console.screen(), "psiii_" + name)

    def pages(self, name, count):
        for page in range((count + ROWS_PER_PAGE - 1) // ROWS_PER_PAGE):
            self.picture(f"{name}_{page + 1:02}")
            self.console.press("RIGHT", 3, 8)


def run(report, rom_path):
    tools = Tools(report, rom_path)
    game, console = tools.game, tools.console

    tools.open(INFO)
    tools.picture("info")

    tools.open(WARP)
    tools.pages("places", 61)
    for row in range(61):                                 # the list opens at the place where the hero is, or at the first
        tools.open(WARP)
        for _ in range(5):
            console.press("LEFT", 3, 6)
        tools.choose_in_long_list(row, wait=1)
        for _ in range(120):                              # the original program takes its time
            if game.ram(0xD005) == b"\0":
                break
            console.run()
        report.data(f"warp {row}", game.ram(0xD005) + game.ram(0xD024, 2) + game.ram(0xD04A, 6), 0xD000)

    tools.open(ENEMY)
    tools.pages("enemies", 171)
    for row in (0, 1, 53, 54, 100, 170):
        for count in range(3 if row < 54 else 2):
            tools.open(ENEMY)
            tools.choose_in_long_list(row)
            tools.choose(count, wait=1)
            report.data(f"enemy {row}, count {count + 1}", console.read(0x0203D3F8, 4) + game.ram(0xD005), 0xD000)
    tools.open(ENEMY)                                     # the enemies really stand there
    tools.choose_in_long_list(1)
    tools.choose(1, wait=400)
    report.data("two enemies", game.ram(0xD2E0, 8), 0xD2E0)

    tools.open(ITEM)
    tools.pages("items", 173)
    tools.open(ITEM)
    tools.choose_in_long_list(40)
    tools.choose(0)
    tools.picture("item_given")
    console.press("A", 3, 20)
    tools.compare("one item", PEOPLE, BAGS)
    tools.open(ITEM)
    for _ in range(17):                                   # until the bag is full
        console.press("A", 3, 10)
        console.press("A", 3, 10)
        console.press("A", 3, 10)
        tools.choose(0)
    tools.compare("a full bag", BAGS)

    console.restore(tools.start)
    game.set_ram(0xC081, b"\x40")                         # poisoned, 1 HP, no TP
    game.set_ram16(0xC0B2, 1)
    game.set_ram16(0xC0B4, 0)
    console.run(2)
    before, tools.start = tools.start, console.state()
    tools.open(RESTORE)
    tools.picture("restored")
    tools.compare("restored", PEOPLE)
    tools.start = before

    tools.open(PARTY)
    tools.picture("party")
    tools.choose(4, wait=1)
    tools.compare("the whole party", (0xD020, 0x0C), (0xD04A, 6))
    for row in range(6):
        tools.open(BOSS)
        tools.choose(row, wait=1)
        report.data(f"boss {row}", game.ram(0xD005) + game.ram(0xD00A) + game.ram(0xD31C, 2), 0xD000)
    for row in range(4):
        tools.open(VEHICLE)
        tools.choose(row, wait=1)
        report.data(f"vehicle {row}", game.ram(0xD007) + game.ram(0xD138, 2), 0xD000)
    tools.open(RANDOM_BATTLE)
    report.data("random battle", game.ram(0xD005), 0xD005)

    tools.open(STORY)
    tools.picture("story")
    for row in range(6):
        tools.open(STORY)
        tools.choose(row)
        console.press("UP", 3, 8)
        console.press("A", 3, 1)
        report.data(f"story {row}", game.ram(0xD007) + game.ram(0xD136, 2), 0xD000)
    tools.open(STORY)
    tools.choose(6)
    tools.pages("flags", 256)
    tools.choose_in_long_list(0x23)
    for button in ("RIGHT", "RIGHT", "RIGHT", "LEFT", "B"):
        console.press(button, 3, 8)
    tools.compare("a changed flag", (0xBF00, 0x100))
    console.press("A", 3, 8)
    console.press("A", 3, 8)
    tools.compare("a cleared flag", (0xBF00, 0x100))

    tools.open(SOUND)
    tools.pages("songs", 42)

    # Levels grow by chance, as in the game itself: only what is certain can be compared.
    for level in range(4):
        for best in range(2):
            tools.open(LEVELS)
            console.press("UP", 3, 6)
            tools.choose(level)
            if not best:
                console.press("UP", 3, 6)
            console.press("A", 3, 40)
            name = f"level {10 * (level + 1)}, best things {best}"
            report.data(name + ", bags", game.ram(*BAGS), BAGS[0])
            for person in range(5):
                record = 0xC080 + 0x80 * person
                report.data(f"{name}, person {person}", game.ram(record + 0x2D) + game.ram(record + 0x3A, 4) +
                            game.ram(record + 0x70, 1), record)
                hp, tp = game.ram(record + 0x32, 2), game.ram(record + 0x34, 2)
                report.equal((hp, tp), (game.ram(record + 0x2E, 2), game.ram(record + 0x30, 2)), name + ": HP and TP")

    tools.open(FINISHED)
    report.data("finished mark", console.read(games.SAVE_MEMORY + games.FINISHED_MARK, 6))
