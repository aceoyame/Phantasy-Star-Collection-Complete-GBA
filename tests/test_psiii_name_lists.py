"""III-02: real shop SELL member list, Japanese and English/custom names."""
import test_shared_saves
import test_psiii_options_at_work as options
from test_psiii_compact_names import NAMES, JAPANESE


def run(report, rom_path):
    game = test_shared_saves.continue_3(rom_path, test_shared_saves.example("psiii_level_41.sav"))
    console = game.console
    for person, name in enumerate(NAMES):
        game.set_ram(0xC0A7 + 0x80 * person, name + b"\xfc")
    before = [game.ram(0xC0A7 + 0x80 * person, 5) for person in range(5)]
    start = console.state()
    for setting, labels in ((1, JAPANESE), (0, NAMES)):
        console.restore(start)
        game.set_options(names=setting)
        options.leave_inn(game)
        game.go_to(240, 320, 328, (0, 1))
        console.press("UP", 20, 10)
        for button in ("A", "DOWN", "A"):                 # the shop takes its time to open
            console.press(button, 6, 200)
        raw = console.read(0x0600A000, 0x4000)
        tiles = [int.from_bytes(raw[i:i+2], "little") & 0x3FF for i in range(0, len(raw), 2)]
        for person, label in enumerate(labels):
            report.check(any(tiles[i:i+4] == list(label) for i in range(len(tiles) - 3)),
                         f"NAMES {setting}: SELL list {person} shows {label!r}")
        report.equal([game.ram(0xC0A7 + 0x80 * person, 5) for person in range(5)], before,
                     f"NAMES {setting}: SELL list leaves names unchanged")
        report.picture(console.screen(), f"psiii_name_list_{setting}")
