"""III-02/III-06: long Japanese names in real four-tile portrait fields.

The fixtures change only party name bytes, then follow the existing saved-game
and menu route. Assertions inspect the emulator's rendered tile map and font,
not a Python copy of the replacement routine. Custom names must stay intact.
"""
from pathlib import Path

import test_shared_saves
import test_psiii_options_at_work as options

NAMES = (b"Maia", b"Wren", b"Sean", b"Rhys", b"Wrex")
JAPANESE = (bytes(range(0x80, 0x84)), bytes(range(0x84, 0x88)), bytes(range(0x88, 0x8C)), b"Kein", b"Wrex")
PICTURES = 0x0905D95C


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
        for button, wait in (("B", 120), ("A", 60), ("RIGHT", 30), ("RIGHT", 30)):
            console.press(button, 5, wait)
        # PSIII uses four 32x32 GBA screen blocks for this layer. Ignore the
        # palette and flip flags; compare the actual four adjacent tile indices.
        raw = console.read(0x0600A000, 0x4000)
        tiles = [int.from_bytes(raw[i:i+2], "little") & 0x3FF for i in range(0, len(raw), 2)]
        for person, label in enumerate(labels):
            found = any(tiles[i:i+4] == list(label) for i in range(len(tiles) - 3))
            report.check(found, f"NAMES {setting}: portrait field {person} uses {label!r}")
        report.equal([game.ram(0xC0A7 + 0x80 * person, 5) for person in range(5)], before,
                     f"NAMES {setting}: party names were not renamed")
        if setting:
            pictures = Path(rom_path).read_bytes()[PICTURES - 0x08000000:PICTURES - 0x08000000 + 384]
            report.equal(console.read(0x06001000, 384), pictures,
                         "all twelve compact glyphs come from the existing name artwork")
        report.picture(console.screen(), f"psiii_compact_names_{setting}")
