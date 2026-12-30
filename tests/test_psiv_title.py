"""Phantasy Star IV: back to the title after a lost fight, and from there a new game or the saved one."""
from psc import games

FIGHT, MAP, NOWHERE, FIRST_SCENE = 0xECEE, 0xEC28, b"\0\0", b"\0\x11"
STOPPED = 0x403                               # the display register while the GBA version shows a screen of one colour for ever


def lose_a_fight(game):
    """Walks until there is a fight, and lets the enemies win."""
    console = game.console
    game.spend_some_money()
    for step in range(300):
        console.run(60, ("LEFT", "RIGHT", "UP", "DOWN")[step % 4])
        console.run(20)
        if game.ram(FIGHT) == b"\xff":
            break
    for _ in range(400):
        console.press("A", 4, 40)
        if game.ram(MAP, 2) == NOWHERE and game.ram(FIGHT) == b"\0":
            break
    console.run(1500)


def choose_in_title(console, row):
    console.press("START", 10, 200)                        # past the opening text
    console.press("START", 10, 160)                        # CONTINUE, START, ERASE DATA
    for _ in range(row):
        console.press("DOWN", 1, 50)
    console.press("A", 4, 200)


def story_so_far(game):
    """What a new game begins with: money, story and things.  Not the three chests of CUT CONTENT and the visited part of the World Map,
    which the collection keeps up to date all the time.  (The names behind it are set when the first map opens.)"""
    memory = bytearray(game.ram(0xF000, 0x4E4))
    for first, last in ((0x126, 0x126), (0x12A, 0x12A), (0x134, 0x134), (0x180, 0x1CB)):
        memory[first:last + 1] = bytes(last + 1 - first)
    return bytes(memory)


def run(report, rom_path):
    fresh = games.PhantasyStar4(rom_path, games.PhantasyStar4.example_save())
    fresh.choose_in_launcher(3)
    fresh.console.run(120)
    choose_in_title(fresh.console, 1)
    report.equal(fresh.ram(MAP, 2), FIRST_SCENE, "after power-on START begins the story")

    game = games.PhantasyStar4.at_field(rom_path)
    lose_a_fight(game)
    title = game.console.state()
    choose_in_title(game.console, 1)
    report.equal(game.ram(MAP, 2), FIRST_SCENE, "after a lost fight START begins the story")
    report.check(story_so_far(game) == story_so_far(fresh), "nothing of the lost game is left in the new one")
    before = game.console.screen().tobytes()
    for _ in range(40):
        game.console.press("A", 4, 60)
    report.check(game.console.half(0x04000000) != STOPPED, "the game has stopped")
    report.check(game.console.screen().tobytes() != before, "the opening goes on")

    game.console.restore(title)
    choose_in_title(game.console, 0)
    for _ in range(4):
        game.console.press("START", 3, 100)
    game.console.run(180)
    report.equal(game.ram(MAP, 2), b"\0\x4a", "CONTINUE leads back to the saved place")
