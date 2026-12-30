"""The title, the page with the main games and MORE GAMES.  The desktop version has to show the pages of the GBA version, dot by dot."""
from psc.console import Console, gba_version

PORTABLE = True
MAIN_ROWS, MORE_ROWS = 5, 10


def pages(rom_path):
    """[(name, picture)]"""
    console, out = Console(rom_path), []
    console.run(330)
    title = {console.screen().convert("RGB").tobytes(): console.screen().convert("RGB")}
    for _ in range(80):                                   # PRESS START comes and goes
        console.run(1)
        picture = console.screen().convert("RGB")
        title[picture.tobytes()] = picture
    console.press("START", 10, 200)
    for row in range(MAIN_ROWS):
        out.append((f"main_{row}", console.screen().convert("RGB")))
        if row < MAIN_ROWS - 1:
            console.press("DOWN", 6, 60)
    console.press("A", 6, 120)
    for row in range(MORE_ROWS):
        out.append((f"more_{row}", console.screen().convert("RGB")))
        console.press("DOWN", 6, 60)
    return title, out


def run(report, rom_path):
    title, lists = pages(rom_path)
    if not report.portable:
        for name, picture in lists:
            report.picture(picture, "launcher_" + name)
        return
    with gba_version():
        gba_title, gba_lists = pages(rom_path)
    report.check(set(title) <= set(gba_title) and len(title) == 2, "the title is that of the GBA version, with and without PRESS START")
    for (name, picture), (_, gba) in zip(lists, gba_lists):
        report.check(picture.size == gba.size and picture.tobytes() == gba.tobytes(), f"{name} is the page of the GBA version")
