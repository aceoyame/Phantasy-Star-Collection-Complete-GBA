"""Phantasy Star IV: every row of OPTIONS and of the DEBUG list with its description, and what the entries do."""
from psc import games

PORTABLE = True                               # the portable version can do this, too

SLOT_START = 0x2100
TEAM = [0, 3, 5, 6, 9]                        # Chaz, Rune, Rika, Demi, Kyra


def run(report, rom_path):
    game = games.PhantasyStar4.at_field(rom_path)
    console = game.console
    game.spend_some_money()
    field = console.state()

    if not console.portable:
        WINDOW = (25, 12, 95, 92)                       # where the window of L stands
        ground = console.screen().crop(WINDOW).tobytes()
        game.open_menu()
        report.check(console.screen().crop(WINDOW).tobytes() != ground, "START opens the window with SAVE")
        console.press("B", 5, 60)
        report.check(console.screen().crop(WINDOW).tobytes() == ground, "B closes that window again")
        console.restore(field)

    game.open_menu(row=5)
    for row in range(7):
        report.picture(console.screen(), f"psiv_options_{row + 1}", (game.OPTIONS_WINDOW, game.HELP_WINDOW))
        console.press("DOWN", 4, 20)
    if games.build_kind(rom_path) == "P":
        return

    def down(times):
        for _ in range(times):
            console.press("DOWN", 4, 20)

    def open_list(*rows):
        """Opens the DEBUG list and goes through these rows of it and of the lists behind it (0 = the first)."""
        console.restore(field)
        game.open_menu(row=4)
        for row in rows:
            down(row)
            console.press("A", 4, 120)

    PARTY, BATTLE, TRAVEL, ITEMS, STORY, MUSIC, FINISHED = range(7)
    open_list()
    for row in range(7):
        report.picture(console.screen(), f"psiv_debug_{row + 1:02}", (game.list_window(6), game.HELP_WINDOW))
        down(1)
    for name, page, rows in (("battle", BATTLE, 4), ("travel", TRAVEL, 2)):
        open_list(page)
        for row in range(rows):
            report.picture(console.screen(), f"psiv_{name}_{row + 1}", (game.list_window(rows), game.HELP_WINDOW))
            down(1)

    def level(person):
        return game.ram(0xF500 + 0x80 * person + 9)[0]

    def party():
        return list(game.ram(0xF40A, 5))

    # the PARTY page
    page = ((16, 2, 224, 115), game.HELP_WINDOW)
    open_list(PARTY)
    for row in range(7):
        report.picture(console.screen(), f"psiv_party_{row + 1}", page)
        down(1)
    report.equal(party(), [0, 255, 255, 255, 255], "the party of the saved game")

    def team_from_the_first_row():
        console.press("UP", 4, 20)           # round to READY TEAMS
        console.press("A", 4, 60)
        console.press("A", 4, 90)            # the first one: the level 60 team
        console.press("DOWN", 4, 20)         # and back to the first place

    team_from_the_first_row()
    report.equal(party(), [0, 5, 3, 6, 9], "the level 60 team")
    before = level(0)
    console.press("LEFT", 4, 40)
    report.equal(level(0), before - 1, "Chaz's level after LEFT")
    console.press("RIGHT", 4, 40)
    report.equal(level(0), before, "Chaz's level after RIGHT")
    console.press("LEFT", 90, 40)
    report.check(level(0) < before - 4, "a LEFT that is held runs on")

    console.press("A", 4, 60)                # who stands in the first place
    report.picture(console.screen(), "psiv_party_who", (game.list_window(6), game.HELP_WINDOW))
    down(4)                                  # Gryz: somebody new joins at the leader's level
    leader = level(0)
    console.press("A", 4, 90)
    report.equal(party(), [4, 5, 3, 6, 9], "Gryz in the first place")
    report.check(level(4) >= leader, "Gryz's level")
    down(1)
    console.press("A", 4, 60)                # second place: Rika -> nobody
    for _ in range(6):
        console.press("UP", 4, 20)
    console.press("A", 4, 90)
    report.equal(party(), [4, 3, 6, 9, 255], "an empty place moves to the end")
    console.press("UP", 4, 20)               # from the second row round to READY TEAMS
    console.press("UP", 4, 20)
    console.press("A", 4, 60)
    report.picture(console.screen(), "psiv_ready_teams", (game.list_window(6), game.HELP_WINDOW))
    down(1)
    console.press("A", 4, 90)
    report.equal(party(), [0, 5, 3, 7, 8], "the team for the last battle")
    report.equal([level(person) for person in (0, 5, 3, 7, 8)], [60] * 5, "its levels")
    console.press("A", 4, 60)
    down(2)
    console.press("A", 4, 90)
    report.equal(party(), [0, 1, 2, 3, 5], "the first friends")
    console.press("A", 4, 60)
    console.press("UP", 4, 20)               # round to the last one
    console.press("A", 4, 90)
    report.equal(party(), [0, 255, 255, 255, 255], "Chaz alone")
    console.press("A", 4, 60)
    down(3)
    console.press("A", 4, 90)
    report.equal(party(), [0, 4, 7, 10, 255], "the team of four")
    report.equal([level(person) for person in (0, 4, 7, 10)], [60] * 4, "its levels")
    console.press("A", 4, 60)
    console.press("A", 4, 90)
    report.equal(party(), [0, 5, 3, 6, 9], "the level 60 team")
    report.equal([level(person) for person in TEAM], [60] * 5, "its levels")

    def abilities(person, at=0x62, places=8):
        return set(game.ram(0xF500 + 0x80 * person + at, places))

    report.check(17 in abilities(6), "Demi has the story's Phonon at level 60")
    report.check(16 in abilities(0, 0x52, 16), "Chaz has Megid at level 60")
    down(2)                                  # from LEVEL 60 TEAM round to the second place
    console.press("A", 4, 60)
    down(2)                                  # Rika -> Wren
    console.press("A", 4, 90)
    report.check({32, 14, 15} <= abilities(7), "Wren has Hijammer, Burst Roc and Posibolt at level 60")
    console.press("LEFT", 4, 90)
    report.equal(level(7), 59, "Wren at 59")
    report.check({32, 14, 15} <= abilities(7), "and keeps them when the level goes down")

    # a battle of the lists uses the party as it is, and leads back to its list
    open_list(PARTY)
    team_from_the_first_row()
    console.press("LEFT", 4, 40)
    console.press("B", 4, 60)
    down(BATTLE)
    console.press("A", 4, 60)
    down(3)                                  # RANDOM
    console.press("A", 4, 200)
    report.equal(level(0), 59, "Chaz's level in the battle")
    console.run(300)
    down(2)                                  # RUN
    console.press("A", 4, 300)
    console.press("A", 4, 200)
    report.picture(console.screen(), "psiv_debug_after_battle", (game.list_window(4), game.HELP_WINDOW))

    open_list(FINISHED)
    report.picture(console.screen(), "psiv_counted", (game.HELP_WINDOW,))
    report.equal(console.read(games.SAVE_MEMORY + games.FINISHED_MARK, 5), b"CLR\x01\x08", "the finished mark")
