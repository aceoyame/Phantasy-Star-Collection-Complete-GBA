"""Phantasy Star II: the way to save Nei, step by step through the NEI ROUTE tools and by travelling with her, and all scenes."""
import os
import re

from psc import games

PORTABLE = True                               # the portable version can do this, too

PLACES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "source", "ingame", "ps2_places.h")

RAM_START, RAM_LENGTH = 0xC000, 0x800         # people, things, story: everything the game saves
OPEN_WAY, ALL_TALKS, CLIMATROL, IN_LABS, WAKE_NOW, NEW_THINGS, SCENES, START_ANEW = range(8)
NEI_ROUTE = 10                                # row in the debug menu


class Route:
    def __init__(self, report, rom_path):
        self.report = report
        self.game = games.PhantasyStar2.at_field(rom_path)
        if games.build_kind(rom_path) == "P":
            self.game.set_finished(True)  # Unlock these tools through the production clear record.
        self.console = self.game.console
        with open(PLACES, encoding="utf-8") as header:    # { "PASEO", 0x04, 0x90, 0x20 }: number, y, x
            rows = re.findall(r'"[^"]+", (0x\w+), (0x\w+), (0x\w+)', header.read())
        self.arrivals = {int(number, 16): (int(y, 16), int(x, 16)) for number, y, x in rows}

    def choose(self, row, wait=20):
        for _ in range(row):
            self.console.press("DOWN", 3, 6)
        self.console.press("A", 3, wait)

    def close(self):
        for _ in range(5):
            self.console.press("B", 3, 12)
        self.console.run(20)
        if not self.game.can_walk():                      # one B too many has opened the game's own menu
            self.console.press("B", 3, 30)

    def tool(self, row):
        """START, DEBUG (always the last row), NEI ROUTE, tool.  Leaves the menu open."""
        self.game.open_menu()
        self.console.press("UP", 3, 6)
        self.console.press("A", 3, 20)
        self.choose(NEI_ROUTE)
        self.choose(row)

    def compare(self, name):
        self.game.compare(self.report, name, RAM_START, RAM_LENGTH)
        self.report.data(f"{name}, things", self.game.things())
        self.report.data(f"{name}, shops", self.game.shops())

    def picture(self, name, areas=()):
        if name in ("tool_awake", "tool_new_things") and games.build_kind(self.game.rom_path) == "P":
            name += "_production"                         # a townsman stands one step further there
        self.report.picture_soon(self.console, "psii_nei_" + name, areas)

    def watch(self, name):
        """Goes through a scene; a picture before every press of A."""
        page = 0
        while self.scene_is_running() and page < 60:
            page += 1
            self.picture(f"{name}_{page:02}")
            self.console.press("A", 3, 150)
        self.report.check(1 < page < 60, f"{name}: {page} pages")

    def travel(self, place, party):
        """Goes to a place as the debug menu does it, with these people."""
        y, x = self.arrivals[place]
        self.game.set_ram16(0xC600, len(party) - 1)
        for number, who in enumerate(party):
            self.game.set_ram16(0xC608 + 2 * number, who)
            self.game.set_ram16(0xC002 + 64 * who, 50)    # HP
        for address, value in ((0xC640, place), (0xC642, y), (0xC644, x), (0xF734, 0xFFFF)):
            self.game.set_ram16(address, value)
        self.console.run(200)
        self.report.check(self.game.can_walk(), f"the hero cannot walk in place {place:02X}")

    def scene_is_running(self):
        """A scene shows only the window layer; the portable version has a black frame around it."""
        if self.console.portable:
            return self.console.screen().crop((0, 0, 320, 32)).getbbox() is None
        return self.console.half(0x04000000) & 0x0F00 == 0x0100

    def finish_scene(self):
        """Turns pages until the field has been back for a while; one scene can follow another."""
        quiet = 0
        for _ in range(120):
            if self.scene_is_running():
                quiet = 0
                self.console.press("A", 3, 40)
            else:
                quiet += 1
                self.console.run(20)
            if quiet == 5:
                break

    def is_silent(self, frames=600):
        """Does nobody speak up for so long?"""
        for _ in range(frames // 10):
            self.console.run(10)
            if self.scene_is_running():
                return False
        return True

    def talk(self, name):
        """After an arrival: Nei speaks up without a button, and then every page until the field is back."""
        self.report.check(not self.is_silent(), f"{name}: she speaks up")
        self.console.run(300)                             # until the page is written
        self.picture(name)
        self.finish_scene()
        self.report.check(self.game.can_walk() and not self.scene_is_running(), f"{name}: the field is not back")
        self.report.data("after " + name, self.game.ram(0xC7E0, 16), 0xC7E0)


def run(report, rom_path):
    route = Route(report, rom_path)
    game, console = route.game, route.console
    route.compare("before")
    start = console.state()

    # the tools
    for row, name in ((OPEN_WAY, "open"), (ALL_TALKS, "all_talks"), (IN_LABS, "in_labs"), (WAKE_NOW, "awake")):
        if name != "awake":                               # the last tool goes on where the one before it has ended
            console.restore(start)
        if name == "in_labs":                             # it asks for the 19 talks, and for Nei
            route.tool(ALL_TALKS)
            console.press("A", 3, 20)
            route.close()
            game.set_ram16(0xC600, 1)
            game.set_ram16(0xC60A, 1)
        route.tool(row)
        route.picture("tool_" + name)
        if name == "awake":
            route.finish_scene()
        console.press("A", 3, 20)
        route.close()
        route.compare("tool " + name)
    awake = console.state()
    route.tool(NEW_THINGS)
    route.picture("tool_new_things")
    console.press("A", 3, 20)
    route.close()
    route.compare("tool new things")
    route.tool(START_ANEW)
    console.press("A", 3, 20)
    route.close()
    route.compare("tool start anew")
    console.restore(start)
    route.tool(CLIMATROL)
    console.run(1)
    report.data("go to Climatrol", game.ram(0xC640, 6) + game.ram(0xC735, 3) + game.ram(0xF734, 2), 0xC640)

    # the 19 talks: first in the places, then with the companions
    console.restore(start)
    route.tool(OPEN_WAY)
    console.press("A", 3, 20)
    route.close()
    game.set_ram(0xC7E2, bytes(3))
    game.set_ram(0xC7E9, bytes(1))
    way_open = console.state()
    places = (0x04, 0x00, 0x05, 0x1A, 0x06, 0x1B, 0x07, 0x08, 0x09, 0x33, 0x20, 0x13, 0x36)
    for number, place in enumerate(places):
        route.travel(place, party=(0, 1))
        route.talk(f"talk_{number + 1:02}")
    route.travel(0x04, party=(0, 1))                      # she was here before
    report.check(route.is_silent(), "nothing new in Paseo")
    for who in range(2, 8):                               # one talk for each arrival, and no more
        route.travel(0x05 - who % 2, party=(0, 1, who))
        route.talk(f"talk_{who + 12:02}")
    report.check(route.is_silent(), "all is said")
    report.equal(game.ram(0xC7E2, 3), b"\xff\xff\x07", "all 19 talks are held")

    # after she has come back: the necklace, the swap with the cat, a few words
    console.restore(awake)
    game.set_ram(0xC7E9, b"\0")
    route.travel(0x05, party=(0, 1, 2))
    route.talk("small_talk")
    route.travel(0x06, party=(0, 1, 2))
    route.talk("necklace")
    report.equal(game.ram(0xC7E6), b"\x01", "Nei has the necklace")
    route.travel(0x01, party=(0, 1, 2))
    route.talk("swap_needs_cap")
    report.check(route.is_silent(), "the cat says it once")
    game.set_ram(0xC020, b"\xa9")                         # it wants to see the hero in a Magic Cap; he puts it on where he stands
    route.talk("swap")
    route.compare("swap")
    report.equal(game.ram(0xC7E6), b"\x03", "Nei has the claw")

    # the scenes from beginning to end
    for row, name in ((1, "climatrol"), (2, "labs"), (3, "present"), (4, "exchange")):
        console.restore(way_open)
        game.quiet_nei()                                  # a new arrival; she must not speak before the tool is open
        route.travel(0x04, party=(0, 1, 2, 3))
        route.tool(SCENES)
        route.choose(row, wait=150)
        route.watch(name)
    console.restore(way_open)
    route.tool(SCENES)
    route.choose(5, wait=0)
    for number in range(9):                               # the page of the ending needs no button
        console.run(100)
        route.picture("ending_9_production" if number == 8 and games.build_kind(rom_path) == "P" else f"ending_{number + 1}")
