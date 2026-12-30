"""Phantasy Star IV: a technique that fades the colours of the screen leaves the party alone.

The window's code stands in for the first two instructions of the game's colour fade.  It once kept r9 where the game takes back r10, in
which the battle holds the place of the party: after Nazan the status window could show numbers from nowhere.
"""
import os
import struct
from psc import games

FIGHT, MAP = 0xECEE, 0xEC28
CHARACTERS, SIZE, HP, TP = 0xF500, 0x80, 0x0E, 0x12
SAVE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "saves", "psiv_level_60.sav")


def points(game, field):
    return [struct.unpack(">H", game.ram(CHARACTERS + SIZE * who + field, 2))[0] for who in range(11)]


def run(report, rom_path):
    with open(rom_path, "rb") as file:
        rom = file.read()
    jump, target = struct.unpack_from("<II", rom, 0x8F6D00)
    report.equal(jump, 0xE51FF004, "the colour fade begins with the jump to the window's code")
    instructions = struct.unpack_from("<8I", rom, target - 0x08000000)
    report.check(0xE92D4DF0 in instructions, "which keeps the same registers as the game (r4-r8, r10, fp, lr)")

    with open(SAVE, "rb") as file:
        game = games.PhantasyStar4.at_field(rom_path, file.read())
    console = game.console
    for step in range(400):
        console.run(50, ("LEFT", "RIGHT", "UP", "DOWN")[step % 4])
        console.run(20)
        if game.ram(FIGHT) == b"\xff":
            break
    report.check(game.ram(FIGHT) == b"\xff", "walking about leads to a fight")
    console.run(400)
    hp, tp = points(game, HP), points(game, TP)
    fading = 0
    for _ in range(3):                                                     # three rounds, or until the enemies are gone
        console.press("A", 4, 60)                                          # COMD
        console.press("RIGHT", 4, 30)                                      # Chaz: techniques, the first is NAZAN
        console.press("A", 4, 60)
        before = points(game, TP)
        for _ in range(60):
            console.press("A", 4, 26)
            if game.ram(FIGHT) != b"\xff":
                break
        fading += points(game, TP) != before
        if game.ram(FIGHT) != b"\xff":
            break
    report.check(fading > 0, "the technique was used")
    now_hp, now_tp = points(game, HP), points(game, TP)
    report.check(all(now <= old for now, old in zip(now_hp, hp)), f"nobody has more HP than before: {hp} -> {now_hp}")
    report.check(all(now <= old for now, old in zip(now_tp, tp)), f"nobody has more TP than before: {tp} -> {now_tp}")
