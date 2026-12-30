"""The eight text adventures of Phantasy Star II (Anne, Rudger, Kinds, Shilka, Amia, Huey, Eusis, Nei).

They are Mega Drive programs.  The collection carries them as 68000 code that was translated to the GBA beforehand, without
source, so everything here changes the finished ROM.  The parts in the order in which they were made:

    continuity.py   the picture is converted faster and sound goes on during it: no more gaps in the music
    fm_engine.py    the FM sound chip (YM2612) in ARM code that sounds like the original chip
    speed.py        pacing by the real picture rate, faster loading, faster text
    saves.py        a save menu behind START
    silence.py      no more noise when a game opens
"""
from . import continuity, fm_engine, saves, silence, speed


def apply(rom):
    for part in (continuity, fm_engine, speed, saves, silence):
        part.apply(rom)


def check(rom):
    """Called when the ROM is complete."""
    silence.check(rom)
