#!/usr/bin/env python3
"""Builds the portable version of the collection: the games that run without a GBA so far.

    python3 build_portable.py COLLECTION.gba OUT_DIR [program] [libretro] [test] [--windows] [--originals DIR]

    program      phantasy_star, an ordinary program with a window (needs the SDL2 development files); this is the default
    libretro     phantasy_star_libretro.so, a "core" for RetroArch and similar programs, and for tests/run.py --portable
    test         lockstep and lockstep_md, which compare the translated programs with the original ones
    --windows    makes program and libretro for Windows on another system (needs the compiler x86_64-w64-mingw32-gcc)
    --3ds        makes phantasy_star.3dsx for the Nintendo 3DS instead (needs devkitARM with libctru, or what
                 tools/make_3ds_toolkit.sh makes from their sources; docs/NINTENDO_3DS.md)
    --originals  a folder with cartridge images of Phantasy Star II, III and IV (programs.py says which ones).  Those that are
                 there become part of the program.

The programs of the games are not in this folder: they are translated from the ROM each time (programs.py, z80/, m68000/).
The environment variable CC names another compiler; it has to understand the options of gcc.
"""
import argparse
import hashlib
import json
import os
import shlex
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib
from concurrent.futures import ThreadPoolExecutor

from input_selection import adventure_mask, FULL_MASK
import launcher_pictures
import ps3_texts
from programs import (ADVENTURES, ORIGINALS, ORIGINAL_SHA256, PROGRAMS, RAM_PROGRAM, adventure_image, cartridge_image, find_originals, library_routines,
                      nei_pieces, sound_driver)

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "ingame"))
import gen_script
import script_pack

# Sources by what they are for, as paths from this folder.
MACHINES = ["m68000/m68k.c", "m68000/interpreter.c", "z80/z80_run.c", "sound/psg.c", "sound/ym2413.c", "sound/ym2612.c", "sound/loudspeaker.c",
            "mastersystem/mastersystem.c", "mastersystem/picture.c", "mastersystem/sound.c",
            "megadrive/megadrive.c", "megadrive/vdp.c", "megadrive/picture.c", "megadrive/sound.c", "megadrive/eeprom.c"]
COLLECTION = ["collection/collection.c", "collection/launcher.c", "collection/games.c", "collection/eightbit.c", "collection/adventures.c",
              "collection/megadrive_games.c", "collection/cartridge_saves.c", "collection/gba_memory.c", "collection/coroutine.c",
              "collection/ui_layer_portable.c", "collection/scene_portable.c", "collection/option_effects.c", "collection/ps2_hooks.c",
              "collection/ps2_options.c", "collection/ps2_names.c", "collection/ps3_hooks.c", "collection/ps3_options.c",
              "collection/ps3_tunnels.c", "collection/ps3_names.c", "collection/ps4_hooks.c", "collection/ps4_page_portable.c",
              "collection/live.c", "collection/ps4_tools.c", "collection/ps4_options.c", "collection/ps4_names.c", "collection/ps4_world.c"]
MENUS = ["../ingame/ps1_menu.c", "../ingame/ps1_plus.c", "../ingame/gaiden_menu.c", "../ingame/gaiden_plus.c", "../ingame/clear.c",
         "../ingame/build_kind.c", "../adventures/save_menu.c",
         "../ingame/dungeon_map.c", "../ingame/party.c", "../ingame/ui.c", "../ingame/plus_ui.c", "../ingame/start.c", "../ingame/options.c", "../ingame/scene.c",
         "../ingame/ps2_debug.c", "../ingame/ps2_people.c", "../ingame/ps2_plus.c", "../ingame/ps2_things.c", "../ingame/ps2_nei.c",
         "../ingame/ps2_nei_scenes.c", "../ingame/ps2_nei_tools.c",
         "../ingame/ps3_debug.c", "../ingame/ps3_people.c", "../ingame/ps3_plus.c",
         "../ingame/ps4_ui.c", "../ingame/ps4_menu.c", "../ingame/ps4_party.c", "../ingame/ps4_travel.c", "../ingame/ps4_levels.c", "../ingame/ps4_plus.c", "../ingame/ps4_battle.c"]
# The option Script, if the ROM has it
GENERATIONS = ["../ingame/generations.c", "../ingame/gen_ps1.c", "../ingame/gen_ps2.c"]
GENERATIONS_MARK, GENERATIONS_MAGIC = 0xB47500, b"PSCGEN1\0"
INCLUDES = ["collection", "z80", "m68000", "../ingame", "../adventures"]
WARNINGS = ["-Wall", "-Wextra", "-Wno-missing-field-initializers"]
LIBRARIES = ["-lm", "-lpthread"]


def run(*command):
    subprocess.run(command, check=True)


def in_parallel(function, argument_lists):
    with ThreadPoolExecutor(int(os.environ.get("PSC_JOBS", "4"))) as pool:
        return list(pool.map(lambda arguments: function(*arguments), argument_lists))


def write_if_changed(path, data):
    """Leaves an equal file alone, so that nothing is compiled again for it."""
    if os.path.exists(path):
        with open(path, "rb") as old:
            if old.read() == data:
                return
    with open(path, "wb") as new:
        new.write(data)


# ---- C files that are made from the ROM ---------------------------------------------------------------------------------------


def translate(out, name, image, processor, options):
    """The program of one game as a C file.  Returns its path."""
    image_file, c_file = os.path.join(out, name + ".bin"), os.path.join(out, name + "_program.c")
    write_if_changed(image_file, image)
    run(sys.executable, os.path.join(HERE, processor, "translate.py"), image_file, c_file + ".new", name, *options)
    with open(c_file + ".new", "rb") as new:
        write_if_changed(c_file, new.read())
    os.remove(c_file + ".new")
    return c_file


def translations(rom, originals, out, ta_mask=FULL_MASK):
    """What has to be translated: arguments for translate()."""
    def places(name):
        return os.path.join(HERE, "places", name + ".txt")

    for program in PROGRAMS:
        bank = ["--bank", "7E", os.path.join(out, "ps1_window.bin")] if program.name == "phantasy_star_1" else []
        yield out, program.name, cartridge_image(rom, program), "z80", ["--places", places(program.name), *bank]
    driver_done = False
    for number, name in enumerate(ADVENTURES):
        if not ta_mask & (1 << number):
            continue
        image, all_places = adventure_image(rom, number), os.path.join(out, name + "_places.txt")
        with open(places(name), encoding="ascii") as seen:
            text = seen.read() + "".join(f"{address:06x}\n" for address in (0xFF0000, *library_routines(image)))
        write_if_changed(all_places, text.encode())
        yield out, name, image, "m68000", ["--places", all_places, "--ram", *RAM_PROGRAM]
        if not driver_done:
            yield out, "adventure_driver", sound_driver(image), "z80", ["--places", places("adventure_driver")]
            driver_done = True
    for original, image in originals:
        hooks = os.path.join(out, original.name + "_hooks.txt")
        write_if_changed(hooks, "".join(f"{address:06x} {name}\n" for name, address in original.hooks.items()).encode())
        yield out, original.name, image, "m68000", ["--places", places(original.name), "--hooks", hooks]
        yield out, original.name + "_driver", sound_driver(image, *original.driver), "z80", []


def write_phantasy_star_1_codes(out):
    """What eightbit.c needs besides the ROM: the original instructions, and the Z80 code of the window with the options."""
    window = os.path.join(out, "ps1_window.bin")
    run("z80asm", "-o", window, os.path.join(HERE, "../ingame/ps1_window.asm"))
    with open(window, "rb") as window_file:
        code = window_file.read()
    originals = [(place + i, byte) for place, text in PROGRAMS[0].engine_codes.items() for i, byte in enumerate(bytes.fromhex(text))]
    lines = ["/* made by build_portable.py - do not edit */",
             "static const struct {", "    uint32_t place;", "    uint8_t original;", "} engine_codes[] = {",
             *(f"    {{ 0x{place:05X}, 0x{byte:02X} }}," for place, byte in originals), "};",
             "static const uint8_t window_code[0x4000] = {",
             *("    " + ", ".join(f"0x{byte:02X}" for byte in code[at:at + 16]) + "," for at in range(0, len(code), 16)), "};"]
    write_if_changed(os.path.join(out, "phantasy_star_1_codes.h"), ("\n".join(lines) + "\n").encode())


def write_nei_pieces(rom, out, ta_mask=FULL_MASK):
    lines = ["/* made by build_portable.py - do not edit */", "static const struct {", "    uint8_t number, bytes[0x1000];", "} nei_pieces[] = {"]
    for number, piece in (nei_pieces(rom) if ta_mask & (1 << ADVENTURES.index("nei")) else ()):
        lines += [f"    {{ {number}, {{", *("        " + ", ".join(map(str, piece[at:at + 32])) + "," for at in range(0, len(piece), 32)), "    } },"]
    write_if_changed(os.path.join(out, "nei_pieces.h"), ("\n".join(lines) + "\n};\n").encode())


def write_originals(originals, out, ta_mask=FULL_MASK, collection_crc=None):
    """The images as C, and a header that says which ones there are."""
    names = [original.name for original, image in originals]
    lines = ["#ifndef ORIGINALS_H", "#define ORIGINALS_H", f"#define PSC_TA_MASK 0x{ta_mask:02x}"]
    if collection_crc is not None:
        lines.append(f"#define PSC_COLLECTION_CRC32 0x{collection_crc:08x}u")
    lines += [f"#define HAS_{original.name.upper()} {int(original.name in names)}" for original in ORIGINALS]
    lines += ["enum {", *(f"    {name} = 0x{address:X}," for original in ORIGINALS for name, address in original.hooks.items()), "};", "#endif"]
    write_if_changed(os.path.join(out, "originals.h"), ("/* made by build_portable.py - do not edit */\n" + "\n".join(lines) + "\n").encode())
    paths = []
    for original, image in originals:
        words = struct.unpack(f">{len(image) // 2}H", image)
        lines = ["/* made by build_portable.py - do not edit */", "#include <stdint.h>", f"const uint16_t {original.name}_image[] = {{",
                 *(",".join(map(str, words[at:at + 32])) + "," for at in range(0, len(words), 32)), "};"]
        paths.append(os.path.join(out, original.name + "_image.c"))
        write_if_changed(paths[-1], ("\n".join(lines) + "\n").encode())
    return paths


def has_generations(rom):
    return rom[GENERATIONS_MARK:GENERATIONS_MARK + len(GENERATIONS_MAGIC)] == GENERATIONS_MAGIC


def write_other_texts(rom, originals, out):
    """The texts of III with the Japanese names and the improved ones; an empty list if that game is not there."""
    images = {original.name: image for original, image in originals}
    write_if_changed(os.path.join(out, "ps3_other_texts.h"), ps3_texts.write_header(rom, images.get("phantasy_star_3"),
                                                                             has_generations(rom)).encode())


def write_launcher_pictures(rom_path, out, complete=True):
    """Only when the ROM is another one, because it takes some seconds."""
    header, mark = os.path.join(out, "launcher_pictures.h"), os.path.join(out, "launcher_pictures.crc")
    if not complete:
        print("the launcher gets plain lists")
        write_if_changed(header, b"#define HAS_LAUNCHER_PICTURES 0\n")
        if os.path.exists(mark):
            os.remove(mark)
        return
    with open(rom_path, "rb") as rom_file, open(launcher_pictures.__file__, "rb") as program:
        crc = f"{zlib.crc32(rom_file.read() + program.read()):08X}".encode()
    if os.path.exists(header) and os.path.exists(mark):
        with open(mark, "rb") as mark_file:
            if mark_file.read() == crc:
                return
    write_if_changed(header, launcher_pictures.write_header(rom_path).encode())
    write_if_changed(mark, crc)


def make_c_files(rom, originals, out, ta_mask=FULL_MASK):
    """Everything that is made from the ROM and the originals.  Returns the translated programs and the images."""
    write_phantasy_star_1_codes(out)
    write_nei_pieces(rom, out, ta_mask)
    write_other_texts(rom, originals, out)
    run(sys.executable, os.path.join(HERE, "z80", "interpreter.py"), os.path.join(out, "interpreter.inc"))
    return write_originals(originals, out, ta_mask, zlib.crc32(rom)) + in_parallel(translate, list(translations(rom, originals, out, ta_mask)))


# ---- compiling ------------------------------------------------------------------------------------------------------------------


class Toolkit:
    """What a program for the Nintendo 3DS is made with: an installation of devkitPro (DEVKITPRO and DEVKITARM say where), or the folder
    that tools/make_3ds_toolkit.sh has made (PSC_3DS_TOOLKIT)."""
    PROCESSOR = "-march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft".split()

    def __init__(self):
        own, pro, arm = (os.environ.get(name) for name in ("PSC_3DS_TOOLKIT", "DEVKITPRO", "DEVKITARM"))
        self.flags = [*self.PROCESSOR, "-D__3DS__", "-ffunction-sections", "-fomit-frame-pointer", "-mword-relocations"]
        if own:
            self.compiler, self.tools = "arm-none-eabi-gcc", os.path.join(own, "bin")
            self.flags += ["-mfpu=vfpv2", "-isystem", os.path.join(own, "arm-none-eabi", "include"), "-isystem", os.path.join(own, "include")]
            self.own = own
        elif pro and arm:
            self.compiler, self.tools = os.path.join(arm, "bin", "arm-none-eabi-gcc"), os.path.join(pro, "tools", "bin")
            self.flags += ["-isystem", os.path.join(pro, "libctru", "include")]
            self.own, self.library = None, os.path.join(pro, "libctru", "lib")
        else:
            raise ValueError("--3ds needs DEVKITPRO and DEVKITARM, or PSC_3DS_TOOLKIT: see docs/NINTENDO_3DS.md")

    def link_flags(self):
        """before the objects, behind the objects"""
        if not self.own:
            return [*self.PROCESSOR, "-specs=3dsx.specs", "-L" + self.library], ["-lctru", "-lm"]

        def file_of_gcc(name):
            return subprocess.run([self.compiler, *self.PROCESSOR, "-mfpu=vfpv2", "-print-file-name=" + name], check=True, capture_output=True,
                                  text=True).stdout.strip()
        libraries = [os.path.join(self.own, "lib"), os.path.join(self.own, "arm-none-eabi", "lib")]
        return ([*self.PROCESSOR, "-mfpu=vfpv2", "-nostdlib", "-nostartfiles", "-Wl,-T," + os.path.join(libraries[0], "3dsx.ld"),
                 "-Wl,-d,--emit-relocs,--use-blx,--gc-sections", os.path.join(libraries[0], "3dsx_crt0.o"), file_of_gcc("crti.o"),
                 file_of_gcc("crtbegin.o"), *("-L" + folder for folder in libraries)],
                ["-Wl,--start-group", "-lctru", "-lsysbase", "-lc", "-lm", "-lgcc", "-Wl,--end-group", file_of_gcc("crtend.o"), file_of_gcc("crtn.o")])


class Compiler:
    """Compiles for this computer, for Windows or for the Nintendo 3DS.  Objects are kept in a folder and only made again when something
    has changed."""

    def __init__(self, out, windows, generations=False, script_headers=None, script_key=None, toolkit=None):
        self.windows, self.out, self.toolkit = windows, out, toolkit
        override = os.environ.get("CC")
        self.command = shlex.split(override) if override else [toolkit.compiler if toolkit else "x86_64-w64-mingw32-gcc" if windows else "gcc"]
        self.objects = os.path.join(out, ("objects_3ds" if toolkit else "objects_windows" if windows else "objects") + ("_pack_" + script_key if script_key else "_adapted" if generations else "_original"))
        self.options = ["-DPORTABLE", *(f"-I{os.path.join(HERE, folder)}" for folder in INCLUDES), f"-I{out}"]
        if generations:
            self.options.extend(["-DGENERATIONS", *script_pack.header_flags(script_headers)])
        if toolkit:
            self.options.extend(toolkit.flags)
        elif not windows:
            self.options.append("-fPIC")
        os.makedirs(self.objects, exist_ok=True)

    @staticmethod
    def is_up_to_date(target):
        """The compiler writes next to the object which files it has read: "object: source header header"."""
        try:
            with open(target + ".d", encoding="utf-8") as list_file:
                files = shlex.split(list_file.read().replace("\\\n", " "))[1:]
            return os.path.getmtime(target) >= max(map(os.path.getmtime, files))
        except OSError:                                     # not compiled yet, or a file has gone
            return False

    def compile(self, source, *options):
        """source: a path from this folder, or an absolute one."""
        path = os.path.join(HERE, source)
        target = os.path.join(self.objects, os.path.relpath(path, HERE).replace("..\\", "").replace("../", "").replace("\\", "_").replace("/", "_")[-80:] + ".o")
        if not self.is_up_to_date(target):
            run(*self.command, *self.options, *options, "-MMD", "-MF", target + ".d", "-c", "-o", target, path)
        return target

    def compile_all(self, sources, *options):
        return in_parallel(self.compile, [(source, *options) for source in sources])

    def link(self, name, objects, *options):
        path = os.path.join(self.out, name)
        # Readers must see either complete old bytes or complete new bytes.
        with tempfile.TemporaryDirectory(prefix=".link-", dir=self.out) as folder:
            linked = os.path.join(folder, name)
            run(*self.command, "-o", linked, *objects, *options,
                *(["-Wl,--no-insert-timestamp"] if self.windows else []))
            os.replace(linked, path)
        print("made", path)


def reference_68000(out):
    """Musashi, compiled once.  Its header is also called m68k.h, so it must not see our folders."""
    folder, gcc = os.path.join(HERE, "test", "reference_m68000"), os.environ.get("CC", "gcc")
    objects = [os.path.join(out, name) for name in ("m68kcpu.o", "m68kops.o", "softfloat.o")]
    if not all(map(os.path.exists, objects)):
        generator, options = os.path.join(out, "m68kmake"), ["-O2", "-w", '-DMUSASHI_CNF="our_conf.h"', f"-I{folder}", f"-I{out}"]
        run(gcc, *options, "-o", generator, os.path.join(folder, "m68kmake.c"))
        subprocess.run([generator, out, os.path.join(folder, "m68k_in.c")], check=True, stdout=subprocess.DEVNULL)
        sources = (os.path.join(folder, "m68kcpu.c"), os.path.join(out, "m68kops.c"), os.path.join(folder, "softfloat", "softfloat.c"))
        for source, target in zip(sources, objects):
            run(gcc, *options, "-c", "-o", target, source)
    return objects


def make_program(cc, collection):
    if cc.windows:
        window, libraries = [cc.compile("front/window_windows.c", "-O2", *WARNINGS)], ["-static", "-mwindows", "-lgdi32", "-lmsimg32", "-lwinmm", "-lcomdlg32"]
    else:
        sdl = [shlex.split(subprocess.run(["sdl2-config", what], check=True, capture_output=True, text=True).stdout) for what in ("--cflags", "--libs")]
        window, libraries = [cc.compile("front/window_sdl.c", "-O2", *WARNINGS, *sdl[0])], sdl[1]
    main_object = cc.compile("front/main.c", "-O2", *WARNINGS)
    save_object = cc.compile("front/save_atomic.c", "-O2", *WARNINGS)
    scale_object = cc.compile("front/scale.c", "-O2", *WARNINGS)
    cc.link("phantasy_star.exe" if cc.windows else "phantasy_star", [main_object, save_object, scale_object, *window, *collection], *libraries, *LIBRARIES)


def make_3ds(cc, collection, rom_path=None):
    """phantasy_star.3dsx, with an icon and a name for the list of the Homebrew Launcher"""
    front = cc.compile_all(["front/main_3ds.c", "front/rom_from_card.c", "front/scale.c", "front/second_screen.c"], "-O2", *WARNINGS)
    before, behind = cc.toolkit.link_flags()
    program, about, result = (os.path.join(cc.out, "phantasy_star." + ending) for ending in ("elf", "smdh", "3dsx"))
    run(*cc.command, *before, "-Wl,-Map," + os.path.join(cc.out, "phantasy_star_3ds.map"), "-o", program, *front, *collection, *behind)
    run(os.path.join(cc.toolkit.tools, "smdhtool"), "--create", "Phantasy Star Collection", "All games in one program", "private build",
        os.path.join(HERE, "front", "icon_3ds.png"), about)
    if rom_path:
        # A clean temporary RomFS contains only the matching local input.
        with tempfile.TemporaryDirectory(dir=cc.out, prefix="romfs-") as romfs_dir:
            shutil.copyfile(rom_path, os.path.join(romfs_dir, "collection.gba"))
            run(os.path.join(cc.toolkit.tools, "3dsxtool"), program, result,
                "--smdh=" + about, "--romfs=" + romfs_dir)
    else:
        run(os.path.join(cc.toolkit.tools, "3dsxtool"), program, result, "--smdh=" + about)
    print("made", result)


def make_libretro(cc, collection):
    core = cc.compile("front/libretro.c", "-O2", *WARNINGS)
    cc.link("phantasy_star_libretro." + ("dll" if cc.windows else "so"), [core, *collection], "-shared", *(["-static"] if cc.windows else []), *LIBRARIES)


def make_tests(cc, collection):
    keys = cc.compile("test/keys.c", "-O2", *WARNINGS)
    cc.link("checksums" + (".exe" if cc.windows else ""), [cc.compile("test/checksums.c", "-O2", *WARNINGS), keys, *collection],
            *(["-static"] if cc.windows else []), *LIBRARIES)
    if cc.windows:
        return
    eight_bit = cc.compile_all(["test/lockstep.c", "test/reference.c", "test/reference_z80/z80.c"], "-O2", *WARNINGS)
    cc.link("lockstep", [*eight_bit, keys, *collection], *LIBRARIES)
    cc.link("lockstep_md", [cc.compile("test/lockstep_md.c", "-O2", *WARNINGS), keys, *reference_68000(cc.out), *collection], *LIBRARIES)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("rom", metavar="COLLECTION.gba")
    parser.add_argument("out", metavar="OUT_DIR")
    parser.add_argument("what", nargs="*", choices=["program", "libretro", "test", []], help="default: program")
    parser.add_argument("--windows", action="store_true")
    parser.add_argument("--3ds", dest="n3ds", action="store_true")
    parser.add_argument("--3ds-embed-rom", dest="n3ds_embed_rom", action="store_true",
                        help="embed the matching local collection.gba in the 3DSX RomFS")
    parser.add_argument("--originals", metavar="DIR")
    parser.add_argument("--simple-launcher", action="store_true", help="plain lists instead of the pages of the GBA version, for a computer "
                                                                       "without the emulator of the tests")
    parser.add_argument("--adventures", choices=("auto", "none", "all"), default="auto",
                        help="auto: include available embedded TAs; none: disable all; all: require eight")
    parser.add_argument("--plan-only", action="store_true", help="report available inputs without translation or compilation")
    parser.add_argument("--expected-sha256", help="optional expected collection SHA-256")
    parser.add_argument("--require-all-games", action="store_true", help="fail unless all three exact MD donors are present")
    parser.add_argument("--generations-pack", help="optional replacement used when building a custom ROM")
    args = parser.parse_args()
    if args.n3ds_embed_rom and not args.n3ds:
        parser.error("--3ds-embed-rom requires --3ds")
    makers = {"program": make_program, "libretro": make_libretro, "test": make_tests}

    out = os.path.abspath(args.out)
    os.makedirs(out, exist_ok=True)
    report_path = os.path.join(out, "input-report.json")
    try:
        with open(args.rom, "rb") as rom_file:
            rom = rom_file.read()
        sha = hashlib.sha256(rom).hexdigest()
        if args.expected_sha256 and sha != args.expected_sha256.lower():
            raise ValueError("collection SHA-256 mismatch")
        script_headers, script_receipt, script_key = None, None, None
        marker = rom[GENERATIONS_MARK + 8:GENERATIONS_MARK + 16]
        if has_generations(rom) and marker == script_pack.MAGIC:
            script_key = rom[GENERATIONS_MARK + 16:GENERATIONS_MARK + 48].hex()
            script_headers = os.path.join(out, ".psc-script-headers", script_key)
            script_receipt = gen_script.generate(script_headers, args.generations_pack)
            if script_receipt["pack_sha256"] != script_key:
                raise ValueError("dialogue pack does not match collection ROM")
        elif args.generations_pack:
            raise ValueError("the supplied collection ROM has no matching imported-dialogue marker")
        elif has_generations(rom):
            raise ValueError("This is an older Adapted ROM. Rebuild the GBA ROM with the included Generations tables.")
        if args.n3ds and (args.windows or args.what):
            raise ValueError("--3ds makes one program and stands alone")
        toolkit = Toolkit() if args.n3ds and not args.plan_only else None
        ta_mask = adventure_mask(rom, args.adventures)
        originals = find_originals(args.originals)
        if args.require_all_games and (len(originals) != len(ORIGINALS) or ta_mask != FULL_MASK):
            raise ValueError("all 14 games require three exact MD donors and all eight embedded text adventures")
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    names = {original.name for original, _ in originals}
    report = {"collection": {"file": os.path.basename(args.rom), "sha256": sha, "bytes": len(rom)},
              "text_adventure_mask": ta_mask,
              "text_adventures": {name: bool(ta_mask & (1 << i)) for i, name in enumerate(ADVENTURES)},
              "originals": {o.name: {"available": o.name in names, "expected_sha256": ORIGINAL_SHA256[o.name],
                                          "expected_crc32": f"{o.crc32:08X}"} for o in ORIGINALS},
              "script_option": has_generations(rom), "script_receipt": script_receipt, "status": "planned"}
    def write_report():
        write_if_changed(report_path, (json.dumps(report, indent=2) + "\n").encode())
    write_report()
    print(json.dumps(report, indent=2))
    if args.plan_only:
        return
    programs = make_c_files(rom, originals, out, ta_mask)
    write_launcher_pictures(args.rom, out, ta_mask == FULL_MASK and not args.simple_launcher)
    generations = has_generations(rom)
    cc = Compiler(out, args.windows, generations, script_headers, script_key, toolkit)
    collection = cc.compile_all(programs, "-O1", "-w")
    collection += cc.compile_all(MACHINES + COLLECTION + MENUS + (GENERATIONS if generations else []), "-O2", *WARNINGS)
    if toolkit:
        make_3ds(cc, collection, args.rom if args.n3ds_embed_rom else None)
    else:
        for what in args.what or ["program"]:
            makers[what](cc, collection)
    report["status"] = "built"
    write_report()


if __name__ == "__main__":
    main()
