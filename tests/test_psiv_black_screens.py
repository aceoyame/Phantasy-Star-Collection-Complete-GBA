"""Phantasy Star IV: what is on the screen while a menu closes, a map is loaded or a fight begins, compared with the original: black on
the way to another map, white when a fight begins, and never the colour of the map behind it.  A critical hit makes the battlefield flash
white."""
import os

import numpy

from psc import games

LAYERS = 0x1F00                               # the bits of the display register that show something
OFF = 0x80                                    # the display register: no picture; the screen is white then
MAP, FIGHT = 0xEC28, 0xECEE
EFFECT = 0x04000050
HITS = 0x0202914A                             # bits 0-3: who is hit; 4-7: and it is critical


def light(console):
    """(darkest, brightest, mean) of the picture"""
    picture = numpy.asarray(console.screen().convert("L"))
    return int(picture.min()), int(picture.max()), float(picture.mean())


class Watched:
    """Runs the game frame by frame and notes each picture without layers that is not black, or not white when a fight begins."""
    def __init__(self, report, game):
        self.report, self.game, self.console = report, game, game.console
        self.frames = self.dark = self.white = 0

    def run(self, frames, button="", name=""):
        before = 0
        for _ in range(frames):
            self.console.run(1, button)
            now = self.console.half(0x04000000)
            self.report.check(not now & OFF, f"{name}: the picture is switched off") if now & OFF else None
            if not now & LAYERS and not before & LAYERS:    # for a whole frame
                lowest, highest, _ = light(self.console)
                if self.console.half(EFFECT) & 0xC0 == 0x80:           # everything is brighter: a fight begins
                    self.white += 1
                    self.report.check(lowest > 240, f"{name}: a fight begins, and the screen is not white: {lowest}") if lowest <= 240 else None
                else:
                    self.dark += 1
                    if highest > 8 and lowest == highest:
                        self.report.check(False, f"{name}: the screen has one colour, {highest}")
            before = now
        self.frames += frames

    def press(self, button, wait, name):
        self.run(4, button, name)
        self.run(wait, "", name)


def begin_of_a_fight(report, rom_path):
    """The map becomes brighter until it is white, and the battlefield comes out of the white."""
    with open(os.path.join(games.SAVES, "psiv_level_60.sav"), "rb") as file:
        game = games.PhantasyStar4.at_field(rom_path, file.read())
    game.spend_some_money()
    console = game.console
    field = light(console)[2]
    console.run(30)
    course = []
    for frame in range(6000):
        console.run(1, ("LEFT", "UP", "RIGHT", "RIGHT", "DOWN", "LEFT", "DOWN", "UP")[frame // 60 * 7 % 8])
        if console.half(EFFECT) & 0xC0 == 0x80:         # everything becomes brighter.  (How much cannot be read, on a GBA and in mGBA.)
            break
    for _ in range(60):
        course.append(light(console)[2])
        console.run(1)
    white = [number for number, value in enumerate(course) if value > 240]
    if not report.check(bool(white), "a fight begins with a white screen"):
        return
    first, last = white[0], white[-1]
    report.check(first >= 8 and all(a <= b + 1 for a, b in zip(course[:first], course[1:first + 1])), f"the map becomes brighter: {[round(v) for v in course[:first + 1]]}")
    report.check(white == list(range(first, last + 1)), "and stays white until the battlefield is there")
    out = course[last:last + 7]
    report.check(all(a >= b - 1 for a, b in zip(out, out[1:])) and out[-1] < 150 and field < 150, f"which comes out of the white: {[round(v) for v in out]}")

    # a critical hit: this makes one of each hit
    normal, flashing = course[-1], []
    for frame in range(1200):
        hit = console.read(HITS, 1)[0]
        if hit & 15 and not hit >> 4:
            console.write(HITS, bytes((hit | (hit & 15) << 4,)))
        console.run(1, "A" if frame % 20 < 4 else "")
        now = light(console)[2]
        if flashing or now - normal > 60:
            flashing.append(now - normal > 60)
        if len(flashing) == 14:
            break
    flashes = sum(now and not before for before, now in zip([False, *flashing], flashing))
    report.check(flashes in (2, 3), f"a critical hit: the battlefield flashes {flashes} times")          # three, but with many enemies some frames are left out
    report.check(flashing and not any(flashing[-3:]), "and has its colours again")


def run(report, rom_path):
    game = games.PhantasyStar4.at_field(rom_path)
    game.spend_some_money()
    field = game.console.state()
    watched = Watched(report, game)
    for button in ("START", "R", "L"):
        watched.press(button, 60, f"{button} opens")
        watched.press("B", 60, f"{button} closes")
    report.check(watched.dark > 6, f"menus: {watched.dark} dark frames")

    # on foot out of the basement and on, and into fights
    maps, fights, dark = set(), 0, watched.dark
    for walk in range(6):
        game.console.restore(field)
        if games.build_kind(rom_path) == "T":
            game.warp(*((0, 0), (0, 3), (1, 1), (3, 7), (0, 8), (2, 2))[walk], row=(None, 1, 0, None, None, 2)[walk])
            game.console.run(200)
        for step in range(24):
            watched.run(50, ("DOWN", "LEFT", "UP", "RIGHT", "DOWN", "RIGHT")[(step + walk) % 6], f"walk {walk}")
            watched.press("B", 20, f"walk {walk}")
            maps.add(game.ram(MAP, 2))
            fights += game.ram(FIGHT) == b"\xff"
    report.check(len(maps) > (4 if games.build_kind(rom_path) == "T" else 0), f"only {len(maps)} maps")
    report.check(watched.dark > dark or len(maps) == 1, f"walks: {watched.dark - dark} dark frames, {len(maps)} maps, {fights} looks at fights, {watched.white} white frames")
    begin_of_a_fight(report, rom_path)
