"""Phantasy Star IV on the GBA: the music player's vibrato goes below the note as well as above it, as far as the original's.

The track "Ooze" is started from the DEBUG list's MUSIC page; the pitch offsets of its three horn voices are read once a
frame.  The expected swings are the original sound driver's (the portable version runs that driver itself).
"""
from psc import games

VOICE_1, VOICE_SIZE, PITCH_OFFSET = 0x03005EAC, 0x94, 0x50     # the player's records of the FM voices, in fast memory
SWINGS = {0: (-12, 8), 2: (-4, 2), 4: (-8, 8)}                 # voice: lowest and highest offset, in F-number units
MUSIC_ROW = 5                                                  # of the DEBUG list


def run(report, rom_path):
    game = games.PhantasyStar4.at_field(rom_path)
    if games.build_kind(rom_path) == "P":
        game.spend_some_money()  # A cleared untouched save would open the NG+ prompt.
        game.set_finished(True)  # Exercise the unlocked route on a cleared player save.
    console = game.console
    game.open_menu(row=4)
    for _ in range(MUSIC_ROW):
        console.press("DOWN", 4, 20)
    console.press("A", 4, 120)
    console.press("UP", 4, 30)                                 # round to the last track, B4
    console.press("A", 4, 30)

    seen = {voice: set() for voice in SWINGS}
    for _ in range(240):
        console.run(1)
        for voice in SWINGS:
            value = int.from_bytes(console.read(VOICE_1 + voice * VOICE_SIZE + PITCH_OFFSET, 2), "little")
            seen[voice].add(value - 0x10000 if value & 0x8000 else value)
    for voice, swing in SWINGS.items():
        report.equal((min(seen[voice]), max(seen[voice])), swing, f"the vibrato of horn voice {voice + 1}")
