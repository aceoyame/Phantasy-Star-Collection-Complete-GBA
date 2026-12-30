"""launcher_pictures.py - the title and the pages with the games, as the GBA version shows them.

In the ROM they are kept in a form that is not understood yet.  So the ROM is played in the emulator of the tests, and its pictures are taken
while somebody goes through the lists.  build_portable.py calls this.  Without that emulator (tests/README.md) the build stops; with
--simple-launcher it goes on, and the program draws plain lists."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TESTS = os.path.join(HERE, "..", "..", "tests")
WIDTH, HEIGHT, GAMES, MORE_GAMES = 240, 160, 5, 10       # rows of the two lists


def take_pictures(rom_path):
    """The title without and with PRESS START, the first page for each row, MORE GAMES for each row."""
    sys.path.insert(0, TESTS)
    from psc.console import Console                       # needs the emulator
    console = Console(rom_path)
    pictures = []

    def take():
        pictures.append(console.screen().convert("RGB").tobytes())

    console.run(330)
    titles = {}
    for _ in range(80):                                   # PRESS START comes and goes
        console.run(1)
        picture = console.screen().convert("RGB").tobytes()
        titles[picture] = titles.get(picture, 0) + 1
    often = sorted(titles, key=titles.get, reverse=True)[:2]
    pictures += sorted(often, key=lambda picture: sum(picture))
    console.press("START", 10, 200)
    for row in range(GAMES):
        take()
        if row < GAMES - 1:
            console.press("DOWN", 6, 60)
    console.press("A", 6, 120)
    for _ in range(MORE_GAMES):
        take()
        console.press("DOWN", 6, 60)
    return pictures


def pack(picture):
    """Up to 256 colours; then pairs: how often, which colour."""
    dots = [picture[at:at + 3] for at in range(0, len(picture), 3)]
    colours = sorted(set(dots))
    if len(colours) > 256 or len(dots) != WIDTH * HEIGHT:
        raise ValueError(f"{len(colours)} colours, {len(dots)} dots")
    number = {colour: i for i, colour in enumerate(colours)}
    packed, at = [], 0
    while at < len(dots):
        count = 1
        while count < 255 and at + count < len(dots) and dots[at + count] == dots[at]:
            count += 1
        packed += [count, number[dots[at]]]
        at += count
    return colours, packed


def write_header(rom_path):
    try:
        pictures = take_pictures(rom_path)
    except (ImportError, OSError) as reason:
        raise RuntimeError(f"no pictures for the launcher, because the emulator of the tests is missing: {reason}\n"
                           "See tests/README.md, or build with --simple-launcher.") from reason
    lines = ["/* made by launcher_pictures.py - do not edit */", "#define HAS_LAUNCHER_PICTURES 1",
             f"enum {{ PICTURE_TITLE, PICTURE_PRESS_START, PICTURE_FIRST_PAGE, PICTURE_MORE_GAMES = {2 + GAMES}, PICTURES = {len(pictures)} }};"]
    for i, (colours, packed) in enumerate(map(pack, pictures)):
        lines += [f"static const uint32_t colours_{i}[] = {{ {', '.join(f'0x{c[2]:02X}{c[1]:02X}{c[0]:02X}' for c in colours)} }};",
                  f"static const uint8_t picture_{i}[] = {{", *("    " + ",".join(map(str, packed[at:at + 40])) + "," for at in range(0, len(packed), 40)), "};"]
    lines += ["static const struct { const uint32_t *colours; const uint8_t *packed; } launcher_pictures[PICTURES] = {",
              *(f"    {{ colours_{i}, picture_{i} }}," for i in range(len(pictures))), "};"]
    return "\n".join(lines) + "\n"
