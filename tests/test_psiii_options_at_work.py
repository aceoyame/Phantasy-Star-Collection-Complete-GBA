"""Phantasy Star III: what the options do in the game: enemies, rewards, levels, shops, the Escapipe, Dahlia, a new generation, a technique
without TP, the six tunnels."""
import test_shared_saves
from psc import games

PORTABLE = True                               # the portable version can do this, too

HERO, PERSON_SIZE, LEVEL, MAX_HP, HP, TP, ATTACK, EXPERIENCE = 0xC080, 0x80, 0x2D, 0x2E, 0x32, 0x34, 0x36, 0x3A
MESETA, BAG, BAG_SIZE = 0xC040, 0xDE80, 0x20
ENEMY, ENEMY_SIZE, IS_THERE = 0xC980, 0x40, 0x80
MAP, GENERATION, WHAT_COMES_NEXT, WORLDS_REACHED = 0xD022, 0xD01E, 0xD284, 0xBCFE
FIELD, ASKS_FOR_COMMANDS, SHOWS_TEXT = b"\xFF", 0x24, 0x18C                           # in WHAT_COMES_NEXT
KNIFE_IN_HAND, SNOW_GEM = 0x8132, 0xA5
CHOSEN_BATTLE = 0x0203D3F8                    # ingame/ps3.h: CHOSEN_ENEMY


def ask_for_battle(game, enemy=5, count=3):
    game.console.write(CHOSEN_BATTLE, (0x46540000 | enemy << 4 | count).to_bytes(4, "little"))
    game.set_ram(0xD005, (game.ram(0xD005)[0] | 2,))


class Fight:
    def __init__(self, rom_path, **options):
        self.game = games.PhantasyStar3.at_field(rom_path)
        self.game.set_options(**options)
        self.game.set_ram16(BAG, 2)
        self.game.set_ram16(BAG + 2, KNIFE_IN_HAND)
        ask_for_battle(self.game)
        self.game.console.run(300)

    def enemies(self):
        for number in range(8):
            place = ENEMY + ENEMY_SIZE * number
            if self.game.ram(place)[0] & IS_THERE:
                yield place

    def hit_points(self):
        return [self.game.ram16(enemy + HP) for enemy in self.enemies()]

    def win(self, level=None, experience=0):
        """Returns what the hero and the purse have got, and the hero's level."""
        game = self.game
        if level:
            game.set_ram(HERO + LEVEL, (level,))
            game.set_ram(HERO + EXPERIENCE, experience.to_bytes(4, "big"))
        before = game.ram(HERO + EXPERIENCE, 4), game.ram(MESETA, 4)
        for field in (MAX_HP, HP, ATTACK):
            game.set_ram16(HERO + field, 900)
        for step in range(80):
            for enemy in self.enemies():
                if game.ram16(enemy + HP) > 1:
                    game.set_ram16(enemy + HP, 1)
            game.console.press("A", 4, 40)
            if step > 10 and game.ram(WHAT_COMES_NEXT) == FIELD:
                break
        after = game.ram(HERO + EXPERIENCE, 4), game.ram(MESETA, 4)
        gains = [int.from_bytes(new, "big") - int.from_bytes(old, "big") for old, new in zip(before, after)]
        return (*gains, game.ram(HERO + LEVEL)[0])


def check_fights(report, rom_path):
    for setting, points in ((0, 120), (1, 60), (2, 180), (3, 240)):
        report.equal(Fight(rom_path, enemies=setting).hit_points(), [points] * 3, f"hit points with ENEMIES {setting}")
    report.equal(Fight(rom_path).win()[:2], (2370, 1860), "experience and Meseta for three Azufires")
    for times in (1, 3):
        report.equal(Fight(rom_path, experience=times).win()[:2], (2370 * (times + 1), 1860), f"EXPERIENCE x{times + 1}")
        report.equal(Fight(rom_path, meseta=times).win()[:2], (2370, 1860 * (times + 1)), f"MESETA x{times + 1}")
    # Rhys at his last level, with experience for more
    for fixes, level in ((0, 40), (1, 41)):
        report.equal(Fight(rom_path, fixes=fixes).win(40, 90_000_000)[2], level, f"level after 40, BUG FIXES {fixes}")


# ---- shops ----

SHOPS = {4: (240, 280), 11: (344, 248), 20: (642, 216), 23: (672, 216), 28: (650, 216), 31: (750, 216)}      # map, place of the clerk


def shelves(rom_path, shop, reached=0, bag=(), money=0, **options):
    """Goes in and speaks to the clerk.  Returns the game and the numbers of the five things, FF = nothing."""
    game = games.PhantasyStar3.at_field(rom_path)
    game.set_options(**options)
    game.set_ram(WORLDS_REACHED, (reached,))
    game.set_ram(MESETA, money.to_bytes(4, "big"))
    game.set_bag(0, *bag)
    place, y = SHOPS[shop]
    game.go_to(place, 320, y + 48, (0, 1))
    game.console.press("UP", 20, 10)
    game.console.press("A", 6, 60)
    return game, [game.ram16(0xD068 + 2 * i) >> 4 & 255 for i in range(5)]


def check_shops(report, rom_path):
    cut_things = {4: "5a48667d", 11: "22159a9d", 20: "0203063a", 23: "00010203", 28: "03000102", 31: "00010203"}
    for shop, restored in ((4, 0x50), (11, 0x1E), (20, 0x70), (23, 0x27), (28, 0x32), (31, 0x4D)):
        others = list(bytes.fromhex(cut_things[shop]))
        report.equal(shelves(rom_path, shop, cut=1)[1], others + [restored], f"shop {shop}, CUT CONTENT")
        if shop == 20:
            others[3] = 0xFF                              # two places were empty here
        report.equal(shelves(rom_path, shop)[1], others + [0xFF], f"shop {shop}")

    both_ends = 0x30
    for reached, bag, cut, last, when in ((both_ends, (), 0, SNOW_GEM, "both worlds seen"), (both_ends, (), 1, SNOW_GEM, "with CUT CONTENT"),
                                          (0x1F, (), 0, 0xFF, "one world not seen"), (both_ends, (SNOW_GEM,), 0, 0xFF, "Rhys has one")):
        report.equal(shelves(rom_path, 23, reached, bag, snow=1, cut=cut)[1][4], last, f"SNOW GEM, {when}")
    for money, bought in ((4999, 0), (5000, 1)):
        game, _ = shelves(rom_path, 23, both_ends, money=money, snow=1)
        for button, wait in (("A", 90), ("A", 90), *[("DOWN", 14)] * 4, ("A", 90), ("A", 90), ("A", 90), ("A", 90)):
            game.console.press(button, 6, wait)
        report.equal(game.ram16(BAG) // 2, bought, f"a Snow gem for {money} Meseta")
        report.equal(int.from_bytes(game.ram(MESETA, 4), "big"), money - 5000 * bought, f"purse with {money} Meseta")


# ---- the map ----

def check_escapipe(report, rom_path):
    way_out, prison = (0, 1744, 312), 0
    for in_dungeon, known, free, options, works in ((1, 1, 1, {}, 1), (0, 1, 1, {}, 0), (1, 1, 0, {}, 1), (1, 1, prison, {"fixes": 1}, 0),
                                                    (1, 1, 1, {"fixes": 1}, 1), (0, 1, 1, {"warp": 1}, 1), (0, 0, 1, {"warp": 1}, 0)):
        game = games.PhantasyStar3.at_field(rom_path)
        game.set_options(**options)
        game.set_bag(0, 0x06, 0x07)                       # Escapipe, Monitor
        game.set_ram(0xBF07, (255 * free,))
        for address, value in zip((0xD12A, 0xD12C, 0xD12E), way_out if known else (0, 0, 0)):
            game.set_ram16(address, value)
        game.set_ram(0xD130, (45, 2))
        game.set_ram(0xD007, (game.ram(0xD007)[0] & 0xEF | 0x10 * in_dungeon,))
        for button, wait in (("B", 80), *[("A", 60)] * 4):
            game.console.press(button, 6, wait)
        game.console.run(400)
        where = game.ram16(MAP), game.ram16(HERO + 8), game.ram16(HERO + 10)
        title = f"Escapipe, dungeon {in_dungeon}, way out {known}, free {free}, {options}"
        report.equal((where == way_out, game.ram16(BAG)), (bool(works), 4 - 2 * works), title)


def check_dahlia(report, rom_path):
    for fixes, flags, background in ((0, 0, None), (1, 2, 0x18)):
        game = games.PhantasyStar3.at_field(rom_path)
        game.set_options(fixes=fixes)
        game.go_to(18, 496, 272, (6, 0), wait=200)
        report.equal(game.ram(0xD004)[0] & 2, 2, "enemies in the world around")
        game.go_to(500, 400, 400, (6, 6), wait=200)
        report.equal(game.ram(0xD004)[0] & 2, flags, f"enemies on Dahlia, BUG FIXES {fixes}")
        if background:
            report.equal(game.ram16(0xD028), background, "picture behind the battles on Dahlia")


def check_new_generation(report, rom_path):
    """Everybody has things of the old story: 07 3C A1 A8 AA AC, and others."""
    things = (0x07, 0x3C, 0x13, 0xA0, 0xA1, 0xA8, 0xA9, 0xAA, 0xAB, 0xAC)
    for fixes, warp in ((0, 0), (1, 0), (0, 1), (1, 1)):
        game = games.PhantasyStar3.at_field(rom_path)
        game.set_options(fixes=fixes, warp=warp)
        for person in range(5):
            game.set_bag(person, *things)
        game.set_ram(0xD12A, bytes(range(1, 9)))          # the way out
        game.set_ram(0xD007, (0x18,))                     # in a dungeon; the game shall go on with ...
        game.set_ram16(0xD136, 1)                         # ... the first son
        for _ in range(80):
            game.console.press("A", 4, 40)
            if game.ram16(GENERATION) == 1:
                break
        game.console.run(120)
        title = f"new hero, BUG FIXES {fixes}, MAP WARP {warp}"
        report.equal(game.ram(0xD007)[0] & 0x10, 0 if fixes else 0x10, f"{title}: in a dungeon?")
        report.equal(game.ram(0xD12C, 4).hex(), "00000000" if warp else "03040506", f"{title}: way out")
        for person in (1, 2):
            bag = [game.ram16(BAG + BAG_SIZE * person + 2 + 2 * i) >> 4 for i in range(game.ram16(BAG + BAG_SIZE * person) // 2)]
            # without the option the game takes only one Monitor away
            expected = [0x13, 0xA0, 0xA9, 0xAB] if fixes else [thing for thing in things if thing != 0x07]
            report.equal(bag, expected, f"{title}: bag {person}")


def leave_inn(game):
    """The example save is at an inn, and the talk goes on there."""
    for _ in range(30):
        game.console.press("B", 6, 60)
        if game.ram(WHAT_COMES_NEXT) == FIELD and game.ram16(0xD012) == 0x10:
            break
    game.console.run(120)


def wait_for_commands(game):
    """The battle begins."""
    for _ in range(300):
        game.console.run(10)
        if game.ram16(WHAT_COMES_NEXT) == SHOWS_TEXT:
            game.console.press("A", 4, 10)
        if game.ram16(WHAT_COMES_NEXT) == ASKS_FOR_COMMANDS:
            break


def check_technique_without_tp(report, rom_path):
    """Mieu shall use a technique, but has no TP.  With BUG FIXES the game asks again, otherwise the round begins."""
    save = test_shared_saves.example("psiii_level_41.sav")
    for fixes in (0, 1):
        game = test_shared_saves.continue_3(rom_path, save)
        console = game.console
        game.set_options(fixes=fixes)
        leave_inn(game)
        for person in range(5):
            game.set_ram16(HERO + PERSON_SIZE * person + TP, 0)
        ask_for_battle(game)
        wait_for_commands(game)
        # one by one, Mieu, technique, the first one, and the message is read
        for button in ("UP", "RIGHT", "A", "RIGHT", "A", "DOWN", "A", "A", "A"):
            console.press(button, 6, 50)
        report.equal(game.ram16(WHAT_COMES_NEXT) == ASKS_FOR_COMMANDS, bool(fixes), f"technique without TP, BUG FIXES {fixes}")


# ---- tunnels ----

# door: map, place; behind it: map and place; the two ends of the tunnel: map and place
DOORS = (((2, 2320, 1488), (140, 176, 512)), ((2, 240, 864), (510, 1520, 728)), ((4, 2224, 1528), (592, 176, 568)),
         ((6, 1072, 336), (592, 1584, 440)), ((6, 976, 1504), (142, 176, 512)), ((8, 2544, 464), (142, 1552, 512)),
         ((8, 752, 464), (140, 1552, 512)), ((8, 272, 720), (144, 1552, 256)), ((10, 2992, 624), (144, 176, 768)),
         ((10, 1072, 348), (512, 1520, 728)), ((12, 3056, 696), (510, 208, 344)), ((12, 2352, 1404), (512, 208, 344)))
EXITS = {140: (((208, 504), (2, 2320, 1536)), ((1584, 504), (8, 736, 512))), 142: (((208, 504), (6, 976, 1536)), ((1584, 504), (8, 2544, 512))),
         144: (((208, 752), (10, 2992, 672)), ((1584, 240), (8, 272, 800))), 510: (((240, 336), (12, 3056, 728)), ((1552, 728), (2, 240, 888))),
         512: (((240, 336), (12, 2352, 1440)), ((1552, 728), (10, 1072, 384))), 592: (((208, 568), (4, 2304, 1552)), ((1616, 440), (6, 1088, 384)))}
ALL_WORLDS, TUNNEL_WAS_USED = 0x3F, 0x40


def view_of(x, y):
    return max(0, (x - 160) // 32), max(0, (y - 112) // 32)


def where(game):
    return game.ram16(MAP), game.ram16(HERO + 8), game.ram16(HERO + 10)


def at_door(rom_path, door, reached=ALL_WORLDS, bag=(SNOW_GEM,), **options):
    game = games.PhantasyStar3.at_field(rom_path)
    game.set_options(**options)
    game.set_ram(WORLDS_REACHED, (reached,))
    game.set_bag(0, *bag)
    place, x, y = door
    game.go_to(place, x, y, view_of(x, y), wait=260)
    return game


def enemies_that_live_here(game):
    """Asks for many battles.  Returns all pairs of enemy and number that come."""
    console, pairs = game.console, set()
    start = console.state()
    for wait in range(24):
        console.restore(start)
        console.run(3 * wait)
        game.set_ram(0xD2E0, bytes(8))
        game.set_ram(0xD005, (game.ram(0xD005)[0] | 2,))
        for _ in range(80):
            console.run(2)
            group = game.ram(0xD2E0, 8)
            if any(group):
                break
        pairs |= {group[i:i + 2].hex() for i in range(0, 8, 2) if group[i + 1]}
    console.restore(start)
    return sorted(pairs)


def check_tunnels(report, rom_path):
    shown = set()
    for door, arrival in DOORS:
        title = f"door {door}"
        game = at_door(rom_path, door, tunnels=1, snow=1)
        if arrival[0] in (140, 512) and arrival[0] not in shown:
            report.picture(game.console.screen(), f"psiii_tunnel_{arrival[0]}_door")
        report.equal(game.ram(WORLDS_REACHED)[0], ALL_WORLDS | TUNNEL_WAS_USED, f"{title}: worlds that were reached")
        game.console.press("A", 6, 250)                   # "... glows and you are inside"
        report.equal(where(game), arrival, f"{title}: inside")
        if arrival[0] not in shown:
            shown.add(arrival[0])
            report.equal(enemies_that_live_here(game), ["0601", "0f01", "1002", "1201", "1b01"], f"{title}: enemies")
            start = game.console.state()
            for (x, y), world in EXITS[arrival[0]]:
                game.console.restore(start)
                game.go_to(arrival[0], x, y, view_of(x, y), wait=400)
                report.equal(where(game), world, f"way out of {arrival[0]} at {x}, {y}")

    # doors that stay closed: the party is still in front of it, a little further down
    to_terminus, to_frigidia = DOORS[0][0], DOORS[11][0]
    for door, settings in ((to_terminus, {}), (to_terminus, {"snow": 1}), (to_terminus, {"tunnels": 1, "reached": 0x37}),
                           (to_frigidia, {}), (to_frigidia, {"tunnels": 1}), (to_frigidia, {"tunnels": 1, "snow": 1, "bag": ()})):
        game = at_door(rom_path, door, **settings)
        report.equal(where(game), (door[0], door[1], door[2] + 8), f"door {door} with {settings}")

    # the worlds are written down without the options, too
    game = games.PhantasyStar3.at_field(rom_path)
    game.set_ram(WORLDS_REACHED, (0,))
    seen = 0
    for world, bit in ((2, 1), (14, 2), (6, 4), (8, 8), (10, 16), (12, 32)):
        game.go_to(world, 1000, 600, (26, 15))
        seen |= bit
        report.equal(game.ram(WORLDS_REACHED)[0], seen, f"worlds reached after map {world}")


def run(report, rom_path):
    check_fights(report, rom_path)
    check_shops(report, rom_path)
    check_escapipe(report, rom_path)
    check_dahlia(report, rom_path)
    check_new_generation(report, rom_path)
    check_technique_without_tp(report, rom_path)
    check_tunnels(report, rom_path)
