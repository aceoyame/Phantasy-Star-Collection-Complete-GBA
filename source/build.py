#!/usr/bin/env python3
"""Builds the Phantasy Star Collection ROM pair from the base pair (R2).

    python3 build.py BASE_DIR OUT_DIR                 test build: the debug menus are always open.  PSC_R26-mainline-resized.gba and
                                                      PSC_R26-stage26-scaled.gba
    python3 build.py BASE_DIR OUT_DIR --production    production build: a debug menu opens when its game has been finished
                                                      once, together with New Game Plus
    python3 build.py BASE_DIR OUT_DIR --preset merged-experiment        one ROM with other battles in IV (battle_choice.py)
    python3 build.py BASE_DIR OUT_DIR --no-generations                  without the option Script: original scripts only
    python3 build.py BASE_DIR OUT_DIR --all-combinations                every combination that exists, for testing

What is added to the base, in this order (every part explains itself in its own files):
    adventures/  the eight text adventures: sound, speed, saves
    repairs/     repairs and options of the other games
    window/      PSIV in the GBA's window: camera, story pictures, text window (Stage26)
    psi_screen/  PSI on the small screen: which lines are shown, clear letters
    ingame/      the menus behind START: options, debug, New Game Plus, the way to save Nei
    art/         the pictures of Nei's story
    native8/     I, Phantasy Star Adventure and Gaiden as native code instead of interpreted (Stage26)

Needs Python 3 with Pillow, arm-none-eabi-gcc and z80asm (see README.md).
"""
import argparse
import dataclasses
import hashlib
import json
import os
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "ingame"), os.path.join(HERE, "art")]

import battle_choice                                      # noqa: E402
import gba_extra_selection
from portable.input_selection import adventure_mask
import adventures                                         # noqa: E402  (the path has to be set first)
import gen_script
import install                                            # noqa: E402
import native8                                            # noqa: E402
import ps3_improved                                       # noqa: E402
import psc_art                                            # noqa: E402
import psi_screen                                         # noqa: E402
import window                                             # noqa: E402
from PIL import Image                                     # noqa: E402
from repairs import gaiden, psii, psiii, psiv             # noqa: E402
from rompatch import Rom                                  # noqa: E402

RELEASE = "R26"
LANES = ("MAINLINE", "STAGE26")
BASE = "PSC_0608_FM_R2_{lane}.gba"
BASE_CRC32 = {"MAINLINE": 0xF6572C79, "STAGE26": 0x489F311E}
ROM_SIZE = 32 * 1024 * 1024
BASE_SHA256 = {
    "MAINLINE": "8132c80bb6bcbb81091727e26672f9597f5726063e2f9d6d45ba9241a4fdf38f",
    "STAGE26": "2745b6fa6756928254bb3ac636591bdea89a64043217245675fe94d398b9d971",
}


def verify_base(path, lane):
    with open(path, "rb") as rom_file:
        data = rom_file.read()
    if len(data) != ROM_SIZE or zlib.crc32(data) != BASE_CRC32[lane] or hashlib.sha256(data).hexdigest() != BASE_SHA256[lane]:
        raise ValueError(f"{path}: incorrect base size or hash for {lane}")
    return data


def available_lanes(folder):
    available, missing = [], []
    for lane in LANES:
        path = os.path.join(folder, BASE.format(lane=lane))
        if not os.path.exists(path):
            missing.append(lane)
            continue
        verify_base(path, lane)
        available.append(lane)
    return available, missing



def load_pictures():
    folder = os.path.join(HERE, "art", "pictures")
    pictures = {}
    for name, *_ in psc_art.SLOTS:
        path = psc_art.find(folder, name)
        if path:
            pictures[name] = Image.open(path)
    return pictures


def build_lane(lane, base, pictures, production, ta_mask=0xFF, battles=None, generations=True, script_headers=None):
    path = os.path.join(base, BASE.format(lane=lane))
    rom = Rom(verify_base(path, lane), lane)
    rom.battles = None if battles is None or battles.is_lane(lane) else battles
    if ta_mask:
        adventures.apply(rom)
    for game in (psii, psiii, psiv, gaiden, window, psi_screen):
        game.apply(rom)
    room = install.apply(rom, production, generations, script_headers)
    art_report = psc_art.put(rom.data, pictures)
    if generations:
        size, listed, rooms = ps3_improved.place(rom, native8.small_rooms([room["taken"]])[1], *install.IMPROVED_LIST)
        print(f"{lane}: III, Script Improved: {size} bytes of text, {listed} bytes for the list")
    left_rooms = native8.apply(rom, [room["taken"], *install.MAP_ROOMS.values(), *([*install.GENERATIONS_ROOMS.values(), install.IMPROVED_LIST] if generations else install.PLAIN_ROOMS.values())])
    if generations:
        rooms = install.lay_out_longer_menu(rom, rooms + left_rooms + rom.free_rooms, room["layouts"])
        size, left = install.place_far_texts(rom, rooms, room["far texts"], script_headers)
        print(f"{lane}: I and II, Script: {size} bytes of text in what is left of all rooms, {left} left")
    # Extend the legacy menu table only after all its writers have finished.
    psiv.repair_enemy_move_colours(rom)
    from repairs import psiv_breath
    poses = [psiv_breath.HERE / f"psiv_{name}.4bpp" for name in ("fire", "acid")]
    if any(path.exists() for path in poses):
        if not all(path.is_file() for path in poses):
            raise ValueError("Incomplete IV effects. Import both with tools/import_poses.py")
        from repairs import psiv_flash, psiv_rajago
        psiv_breath.apply(rom)
        psiv_flash.apply(rom)
        psiv_rajago.apply(rom)
    else:
        # Flash and Rajago store their holds in space reserved by install_poses.
        # Leave all three intact if the extra artwork isn't locally available.
        print(f"{lane}: using base IV breath, Flash and Rajago effects (see tools/import_poses.py)")
        if rom.lane == "MAINLINE":
            psiv_breath.install_rows(rom)

    if len(rom.data) != ROM_SIZE:
        raise ValueError("the ROM must be exactly 32 MiB")
    if ta_mask:
        adventures.check(rom)
    gba_extra_selection.apply(rom, ta_mask)
    print(f"{lane}: {rom.changes} changes, menus {room['bytes of code']} bytes, {room['bytes left']} bytes left")
    return rom.data, art_report


LANE_NAMES = {"MAINLINE": "mainline-resized", "STAGE26": "stage26-scaled"}


def file_name(lane, choice, args, ta_mask):
    """PSC_R26-, what the battles look like, and what is different from the usual build."""
    parts = [LANE_NAMES[lane] if choice is None or choice.is_lane(lane) else choice.name()]
    parts += [] if args.generations else ["original-scripts"]
    if getattr(args, "script_key", None):
        parts.append("verbatim-" + args.script_key[:12])
    parts += [] if ta_mask == 0xFF else [f"ta{ta_mask:02X}"]
    parts += ["production"] if args.production else []
    return "PSC_R26-" + "-".join(parts) + ".gba"


def battle_choices(args):
    """[(lane, Choice or None)] in the order in which they are built"""
    if args.all_combinations:
        return [(choice.lane(), choice) for choice in battle_choice.every_combination()]
    choice = battle_choice.from_arguments(args)
    return [(lane, None) for lane in LANES] if choice is None else [(choice.lane(), choice)]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("base", help="folder with the base pair (R2)")
    parser.add_argument("out", help="folder for the new pair")
    parser.add_argument("--production", action="store_true", help="debug menus open with New Game Plus only")
    parser.add_argument("--require-all-lanes", action="store_true", help="require both verified base files")
    parser.add_argument("--plan-only", action="store_true", help="verify inputs and emit a report without building")
    parser.add_argument("--adventures", choices=("auto", "none", "all"), default="auto",
                        help="auto: available embedded adventures; none: disable all; all: require all eight")
    parser.add_argument("--ta-mask", type=lambda s: int(s, 0), metavar="MASK",
                        help="optional eight-bit inclusion mask, bit 0=Anne, bit 7=Nei")
    parser.add_argument("--no-generations", dest="generations", action="store_false",
                        help="without the option Script of I, II and III (ingame/generations.h): the original scripts with the current feature set")
    battles = parser.add_argument_group("battles of Phantasy Star IV", "without any of these, both lanes are built as they always were")
    battles.add_argument("--preset", choices=tuple(battle_choice.PRESETS), help="a complete choice; the options below change single parts of it")
    battles.add_argument("--battle-backgrounds", choices=battle_choice.SIDES)
    battles.add_argument("--normal-enemies", choices=battle_choice.SIDES)
    battles.add_argument("--party-render-size", choices=tuple(battle_choice.PARTY_WORDS), help="resized = mainline, scaled = stage26")
    battles.add_argument("--bosses", choices=battle_choice.SIDES)
    battles.add_argument("--edge-backgrounds", choices=(*battle_choice.SIDES, battle_choice.INHERIT), help="only the battlefield of The Edge")
    battles.add_argument("--all-combinations", action="store_true", help="every combination that exists, one ROM for each")
    battles.add_argument("--output", metavar="FILE", help="name of the ROM, if only one is built")
    parser.add_argument("--generations-pack", help="local verified dialogue pack manifest (PS1/PS2)")
    args = parser.parse_args()
    if args.generations and not args.generations_pack:
        bundled = os.path.join(HERE, "..", "private_generation", "pack.json")
        if os.path.isfile(bundled):
            args.generations_pack = bundled
        else:
            print("Script enabled: Adapted (I and II), Improved (III).")
    if args.generations_pack and not args.generations:
        parser.error("--generations-pack conflicts with --no-generations")
    if args.ta_mask is not None and (not 0 <= args.ta_mask <= 0xff or args.adventures == "all"):
        parser.error("--ta-mask requires 0..255 and cannot be used with --adventures all")
    try:
        choices = battle_choices(args)
    except ValueError as exc:
        parser.error(str(exc))

    os.makedirs(args.out, exist_ok=True)
    try:
        available, missing = available_lanes(args.base)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    script_headers, script_receipt = None, None
    if args.generations:
        script_headers = os.path.join(args.out, ".psc-script-headers", "imported" if args.generations_pack else "adapted")
        try:
            script_receipt = gen_script.generate(script_headers, args.generations_pack)
        except (OSError, ValueError, TypeError, KeyError) as exc:
            parser.error(str(exc))
    args.script_key = script_receipt["pack_sha256"] if script_receipt else None
    masks = {}
    try:
        for lane in available:
            data = verify_base(os.path.join(args.base, BASE.format(lane=lane)), lane)
            selected = adventure_mask(data, args.adventures)
            masks[lane] = selected if args.ta_mask is None else selected & args.ta_mask
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    if args.require_all_lanes and missing:
        parser.error("missing required base lanes: " + ", ".join(missing))
    report_name = "_".join(["build", *([] if choices[0][1] is None else ["all" if args.all_combinations else choices[0][1].name()]),
                            *(["production"] if args.production else []),
                            *(["verbatim-" + args.script_key[:12]] if args.script_key else [] if args.generations else ["original-scripts"])]) + ".json"
    report_path = os.path.join(args.out, report_name)
    result = {}
    report = {"release": RELEASE, "roms": result, "available": available,
              "missing": missing, "text_adventure_masks": masks, "generations": args.generations, "script_receipt": script_receipt, "status": "planned"}
    planned = [(lane, choice) for lane, choice in choices if lane in available]
    if args.output and len(planned) != 1:
        parser.error("--output names one ROM, but this builds " + str(len(planned)))
    if choices[0][1] is not None:
        report["battles"] = {lane + "_" + choice.label(): dataclasses.asdict(choice) for lane, choice in choices}
    def write_report():
        temporary = report_path + ".tmp"
        with open(temporary, "w", encoding="utf-8") as file:
            json.dump(report, file, indent=2)
        os.replace(temporary, report_path)
    write_report()
    print(json.dumps(report, indent=2))
    if args.plan_only:
        return
    if not available:
        parser.error("no verified base lane is available")
    pictures = load_pictures()
    if not pictures:
        print("NOTE: source/art/pictures is missing: the scenes of Nei's story will have no pictures")
    art_report = []
    if not planned:
        parser.error("this choice is built on " + choices[0][0] + ", and its base is missing")
    for lane, choice in planned:
        data, art_report = build_lane(lane, args.base, pictures, args.production, masks[lane], choice, args.generations, script_headers)
        key = lane if choice is None else lane + "_" + choice.label()
        name = args.output or file_name(lane, choice, args, masks[lane])
        with open(os.path.join(args.out, name), "wb") as rom_file:
            rom_file.write(data)
        result[key] = {"file": name, "crc32": f"{zlib.crc32(data):08X}", "sha256": hashlib.sha256(data).hexdigest()}
        report["status"] = "incomplete"
        write_report()

    print("\n".join(art_report))
    for entry in result.values():
        print(entry["crc32"], entry["file"])
    report["status"] = "built"
    write_report()


if __name__ == "__main__":
    main()
