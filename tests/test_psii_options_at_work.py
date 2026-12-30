"""Phantasy Star II: what the options do in the game: enemies, rewards, the Laconian dagger, a shop, techniques of Hugh, two scenes,
names."""
from psc import games

PORTABLE = True                               # the portable version can do this, too

ORIGINAL, NORMAL_GROUP, BOSS = 0, 1, 0x103
ENEMY, ENEMY_SIZE, HP, MAX_HP, MESETA, EXPERIENCE, ATTACK, DEFENSE = 0xC200, 0x40, 0x02, 0x04, 0x0A, 0x0C, 0x1C, 0x1E
PERSON, PERSON_SIZE, PERSON_EXPERIENCE, BARE_ATTACK, RIGHT_HAND = 0xC000, 64, 0x0C, 0x1A, 0x21
HERO, NEI, RUDO, AMY, HUGH, ANNA, KAIN, SHIR = range(8)
LACONIAN_DAGGER = 0x69
AUKBA_THINGS = 16
HOME, THING_STORE, CENTRAL_TOWER, HOUSE_OF_THE_INVENTOR = 1, 7, 8, 13                # numbers of buildings


class Fight:
    def __init__(self, rom_path, group, **options):
        self.game = games.PhantasyStar2.at_field(rom_path)
        self.game.set_options(**options)
        self.game.set_ram16(0xCB00, group)
        self.game.set_ram(0xF600, b"\x14")
        self.game.console.run(240)

    def enemies(self):
        for number in range(8):
            place = ENEMY + ENEMY_SIZE * number
            if self.game.ram16(place + MAX_HP):
                yield place

    def values(self):
        """HP, attack and defense of all enemies"""
        return [tuple(self.game.ram16(enemy + field) for field in (HP, MAX_HP, ATTACK, DEFENSE)) for enemy in self.enemies()]

    def win(self):
        """One blow for each of them.  Returns what the hero and the purse have got."""
        game = self.game
        experience, meseta = game.ram(PERSON + PERSON_EXPERIENCE, 4), game.ram(0xC620, 4)
        for enemy in self.enemies():
            game.set_ram16(enemy + HP, 1)
        for who in range(2):
            game.set_ram16(PERSON + PERSON_SIZE * who + ATTACK, 900)
            game.set_ram16(PERSON + PERSON_SIZE * who + HP, 500)
        for _ in range(150):
            game.console.press("A", 4, 20)
            if game.ram(0xF600) == b"\x0C":
                break
        return tuple(int.from_bytes(now, "big") - int.from_bytes(before, "big") for before, now in
                     ((experience, game.ram(PERSON + PERSON_EXPERIENCE, 4)), (meseta, game.ram(0xC620, 4))))


def check_enemies(report, rom_path):
    for group in (NORMAL_GROUP, 57, BOSS):
        original = Fight(rom_path, group).values()
        report.check(original, f"group {group}: no enemies")
        for setting, hp, other in ((1, 2, 3), (2, 6, 5), (3, 8, 6)):              # quarters
            expected = [(a * hp // 4, b * hp // 4, c * other // 4, d * other // 4) for a, b, c, d in original]
            report.equal(Fight(rom_path, group, enemies=setting).values(), expected, f"group {group}, ENEMIES {setting}")


def check_rewards(report, rom_path):
    experience, meseta = Fight(rom_path, NORMAL_GROUP).win()
    report.equal((experience, meseta), (5, 15), "experience and Meseta for three weak enemies")
    for times in (1, 3):
        reward = Fight(rom_path, NORMAL_GROUP, experience=times, meseta=0).win()
        report.equal(reward, (experience * (times + 1), meseta), f"EXPERIENCE x{times + 1}")
        reward = Fight(rom_path, NORMAL_GROUP, experience=0, meseta=times).win()
        report.equal(reward, (experience, meseta * (times + 1)), f"MESETA x{times + 1}")


def check_dagger(report, rom_path):
    """The option changes while Shir wears it."""
    game = games.PhantasyStar2.at_field(rom_path)
    shir = PERSON + PERSON_SIZE * SHIR
    bare, attack, defense = (game.ram16(shir + field) for field in (BARE_ATTACK, ATTACK, DEFENSE))
    old_weapon = game.things()[16 * (game.ram(shir + RIGHT_HAND)[0] & 0x7F):][14:16]
    without = (attack - old_weapon[0], defense - old_weapon[1])
    game.set_ram(shir + RIGHT_HAND, bytes([LACONIAN_DAGGER]))
    game.set_ram16(shir + ATTACK, without[0] + 4)
    game.set_ram16(shir + DEFENSE, without[1] + 22)
    report.equal(without[0] - bare, attack - bare - old_weapon[0], "attack without the weapon")
    for fixes, values in ((1, (45, 7)), (0, (4, 22)), (1, (45, 7))):
        game.set_options(fixes=fixes)
        game.write_tables()
        report.equal(tuple(game.things()[16 * LACONIAN_DAGGER + 14:][:2]), values, f"the dagger with BUG FIXES {fixes}")
        now = game.ram16(shir + ATTACK) - without[0], game.ram16(shir + DEFENSE) - without[1]
        report.equal(now, values, f"Shir with BUG FIXES {fixes}")


def enter(game, building):
    game.set_ram16(0xF760, building)
    game.set_ram(0xF600, b"\x10")
    game.console.run(250)


def check_shop(report, rom_path):
    for cut, shelves in ((0, "110e00000000"), (1, "110e7e7f0000")):
        game = games.PhantasyStar2.at_field(rom_path)
        game.set_options(cut=cut)
        game.write_tables()
        report.equal(game.shops()[6 * AUKBA_THINGS:][:6].hex(), shelves, f"shop in Aukba, CUT CONTENT {cut}")
        game.set_ram16(0xF766, AUKBA_THINGS)
        enter(game, THING_STORE)
        for _ in range(3):
            game.console.press("A", 4, 60)
        report.picture(game.console.screen(), f"psii_shop_in_aukba_cut_{cut}")


def check_techniques(report, rom_path):
    """Hugh at level 31: RES, with BUG FIXES also GIRES, with CUT CONTENT also RYUFE, which gives 28 TP to somebody."""
    for cut, fixes, count in ((0, 0, 1), (1, 0, 2), (0, 1, 2), (1, 1, 3)):
        name = f"cut_{cut}_fixes_{fixes}"
        game = games.PhantasyStar2.at_field(rom_path)
        console = game.console
        game.set_options(cut=cut, fixes=fixes)
        hugh = PERSON + PERSON_SIZE * HUGH
        for address, value in ((0xC60A, HUGH), (hugh + 0x0A, 31), (hugh + 0x02, 50), (hugh + 0x04, 99), (hugh + 0x06, 60),
                               (hugh + 0x08, 70), (PERSON + 0x06, 5), (PERSON + 0x08, 40)):
            game.set_ram16(address, value)
        game.set_ram(hugh + 0x26, b"\x01")
        game.write_tables()
        console.press("B", 4, 60)                         # the command window, TECH, Hugh
        for button, wait in (("DOWN", 14), ("DOWN", 14), ("A", 60), ("DOWN", 14), ("A", 60)):
            console.press(button, 4, wait)
        report.picture(console.screen(), f"psii_techniques_of_hugh_{name}")
        report.equal(game.ram(hugh + 0x26)[0], count, f"{name}: number of techniques")
        if cut:
            for _ in range(1 + fixes):
                console.press("DOWN", 4, 14)
            console.press("A", 4, 80)
            console.press("A", 4, 100)                    # for the hero
            report.equal((game.ram16(hugh + 0x06), game.ram16(PERSON + 0x06)), (60 - 28, 5 + 28), f"{name}: TP after RYUFE")
            report.picture(console.screen(), f"psii_ryufe_{name}", [(0, 120, 240, 160)])


def check_scenes(report, rom_path):
    """The Central Tower after Climatrol, and the inventor when somebody has the gum already."""
    for cut in (0, 1):
        for building, name in ((CENTRAL_TOWER, "tower"), (HOUSE_OF_THE_INVENTOR, "inventor")):
            game = games.PhantasyStar2.at_field(rom_path)
            game.set_options(cut=cut)
            game.write_tables()
            game.set_ram(PERSON + 0x28, b"\x04")
            if building == CENTRAL_TOWER:
                game.set_ram16(0xC736, 1)
            enter(game, building)
            for page in range(4 if building == CENTRAL_TOWER else 1):
                game.console.run(60)
                report.picture(game.console.screen(), f"psii_{name}_cut_{cut}_{page + 1}", [(0, 100, 240, 160)])
                game.console.press("A", 4, 130)


def introduction(rom_path, who, hero, names):
    """Somebody knocks at the door and says who he is."""
    game = games.PhantasyStar2.at_field(rom_path)
    game.set_options(names=names)
    game.call(HERO, hero)
    game.set_ram16(0xC604, who - 1)                       # how many have come already, who is the next
    game.set_ram16(0xC606, who)
    enter(game, HOME)
    game.console.run(70)
    game.console.press("A", 4, 180)
    return game


def check_introductions(report, rom_path):
    english = {RUDO: "you. My name is Rudo,\nwhich is short for|Rudolf Steiner. Maybe\nyou think",
               AMY: "I am Dr.\nAmy Sage. I heard that\nyou",
               HUGH: ". I\nam Hugh Thompson, a\nBiologist",
               ANNA: "I am Anna\nZirski. I am known as\na guardian",
               KAIN: "My birthin' name\nbe Josh Kain.|Watsamatta",
               SHIR: "just as handsome as they\nsay. I am Shir Gold.\nI am a thief. I care|little"}
    japanese = {RUDO: "you. Let me introduce\nmyself. My name is|Rudger Steiner. Maybe\nyou think",
                AMY: "I am Dr.\nAnne Saga. I hear that\nyou",
                HUGH: ". I\nam Huey Reane, a   \nBiologist",
                ANNA: "I am Amia\nAmirski. I'm known as\na guardian",
                KAIN: "My birth name is\nKinds Ji An. |Watsamatta",
                SHIR: "as handsome as they\nsay. I'm Shilka Levinia.\nI'm a thief. I care  |little"}
    for names, words in ((0, english), (1, japanese)):
        for who in words:
            for hero in ("ROLF", "NAT", "A"):
                text = introduction(rom_path, who, hero, names).text()
                report.check(words[who] in text, f"NAMES {names}, hero {hero}, person {who} says: {text!r}")
                shown = "####" if names and hero == "ROLF" else hero                  # Eusis is a picture
                if who in (RUDO, HUGH, SHIR):
                    report.check(shown in text, f"NAMES {names}: person {who} does not say {hero}: {text!r}")
    text = introduction(rom_path, SHIR, "ROLF", 1).text()
    report.check("I'm|Shilka of the wind!\nNone can catch me! Do" in text, f"Shir: {text!r}")


def check_other_texts(report, rom_path):
    """Shir on her thefts, the others about her, and Lutz to the hero."""
    texts = ((0x919, "I'm Shir of the wind,\nbecause the wind", "I'm Shilka of the wind,\nsince the wind"),
             (0x927, "Hey,Shir is coming\nback!", "Hey,Shilka's on\nher way!"),
             (0x1722, "What? Shir is gone?", "Shilka is missing?!"))
    for number, *words in texts:
        for names in (0, 1):
            game = games.PhantasyStar2.at_field(rom_path)
            game.set_options(names=names)
            game.console.run(5)
            game.set_ram16(0xDE10, 8)                     # the window for texts
            game.set_ram16(0xCD00, number)
            game.console.run(200)
            text = game.text()
            report.check(words[names] in text, f"text {number:X}, NAMES {names}: {text!r}")


def party(game, *people):
    game.set_ram16(0xC600, len(people) - 1)
    for place, who in enumerate(people):
        game.set_ram16(0xC608 + 2 * place, who)


def check_names(report, rom_path):
    """The option is changed in the menu and back again; the player's own names stay as they are."""
    original = ["ROLF", "NEI", "RUDO", "AMY", "HUGH", "ANNA", "KAIN", "SHIR"]
    game = games.PhantasyStar2.at_field(rom_path)
    game.call(HERO, "ROLF")
    report.equal(game.names(), original, "names at the beginning")
    for names, now in ((1, ["ROLF", "NEI", "RUDO", "ANNE", "HUEY", "AMIA", "KAIN", "SHIR"]), (0, original)):
        game.set_options(names=names)
        for people in ((HERO, RUDO, KAIN, SHIR), (HERO, AMY, HUGH, ANNA)):
            party(game, *people)
            console = game.console
            console.run(10)
            title = f"psii_names_{names}_{people[1]}"
            console.press("B", 4, 60)                     # the command window, TECH
            for button, wait in (("DOWN", 14), ("DOWN", 14), ("A", 60)):
                console.press(button, 4, wait)
            report.picture(console.screen(), f"{title}_tech")
            report.equal(game.names(), now, f"names with NAMES {names}")
            for button, wait in (("B", 40), ("UP", 14), ("A", 60), ("DOWN", 14), ("A", 80)):          # STATE, ORDER
                console.press(button, 4, wait)
            report.picture(console.screen(), f"{title}_order")
            for _ in range(3):
                console.press("B", 4, 40)

    game = games.PhantasyStar2.at_field(rom_path)                                    # names that the player has chosen
    for who, name in ((HERO, "NAT"), (RUDO, "BOB"), (AMY, "SUE"), (KAIN, "KAI")):
        game.call(who, name)
    game.set_options(names=1)
    party(game, HERO, RUDO, AMY, KAIN)
    game.console.press("B", 4, 60)
    for button, wait in (("DOWN", 14), ("DOWN", 14), ("A", 60)):
        game.console.press(button, 4, wait)
    report.picture(game.console.screen(), "psii_names_of_the_player")
    report.equal(game.names(), ["NAT", "NEI", "BOB", "SUE", "HUEY", "AMIA", "KAI", "SHIR"], "the player's names")


def check_names_in_battle(report, rom_path):
    for names in (0, 1):
        game = games.PhantasyStar2.at_field(rom_path)
        game.set_options(names=names)
        game.call(HERO, "ROLF")
        party(game, HERO, RUDO, KAIN, SHIR)
        game.console.run(5)
        game.set_ram16(0xCB00, BOSS)
        game.set_ram(0xF600, b"\x14")
        game.console.run(300)
        report.picture(game.console.screen(), f"psii_names_{names}_battle")


def run(report, rom_path):
    check_enemies(report, rom_path)
    check_rewards(report, rom_path)
    check_dagger(report, rom_path)
    check_shop(report, rom_path)
    check_techniques(report, rom_path)
    check_scenes(report, rom_path)
    check_introductions(report, rom_path)
    check_other_texts(report, rom_path)
    check_names(report, rom_path)
    check_names_in_battle(report, rom_path)
