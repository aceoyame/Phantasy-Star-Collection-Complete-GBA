"""install.py - compiles the in-game menus and puts them into the ROM.

    sources                 C (ARM7, Thumb), a few hooks in ARM assembler (hooks_*.s), the window loop of PSI in Z80
    link.ld                 the places where the code goes
    apply(rom, production)  compiles, stores and connects it with the games

The menus themselves are explained in docs/CODE_MAP.md.
"""
import os
import re
import struct
import subprocess
import tempfile
import zlib

import script_pack

from rompatch import PatchError, arm_branch, arm_jump, thumb_call, words

HERE = os.path.dirname(os.path.abspath(__file__))

SOURCES = [
    "hooks_ps2_ps3.s", "dungeon_map.c", "start.c", "options.c", "ui.c", "ui_layer.c", "plus_ui.c", "clear.c", "build_kind.c",
    "ps2_people.c", "ps2_debug.c", "ps2_plus.c", "ps2_things.c", "ps2_nei.c", "ps2_nei_scenes.c", "ps2_nei_tools.c",
    "scene.c", "scene_screen.c",
    "ps3_people.c", "ps3_debug.c", "ps3_plus.c", "ps3_names.s",
    "hooks_ps4.s", "ps4_ui.c", "ps4_menu.c", "ps4_party.c", "ps4_travel.c", "ps4_levels.c", "ps4_plus.c", "ps4_battle.c", "ps4_effects.c",
    "hooks_8bit.s", "ps1_menu.c", "ps1_plus.c", "gaiden_menu.c", "gaiden_plus.c",
]
FLAGS = ("-mcpu=arm7tdmi -mthumb -Os -ffreestanding -fno-builtin -fno-common -fno-jump-tables -nostdlib "
         "-Wall -Wextra -Werror").split()

# The code stands in a part of the old cartridge image of PSIV that nothing reads any more.
LISTS_START, LISTS_END, FREE_END = 0x08B92600, 0x08B95E00, 0x08B96600    # the last part: native8, ROOMS of Mainline
CODE_START, CODE_END = 0x08B81160, 0x08B8F960      # behind it: window/__init__.py, SHOP_ROOM
# Short hooks that have to be near the code of PSII and PSIII: zeros between two routines.
NEAR_START, NEAR_END = 0x08045A50, 0x08045C00
# The function of the 8-bit engine that turns a bank number into an address is replaced as a whole.
BANK_FUNCTION = 0x086CFE88

# Script: Generations (generations.h).  More rooms in the old cartridge image of PSIV: the end of the second room for pictures (art/,
# AREAS), and two pieces of 68000 code from native8/dead_code.txt, which native8/ leaves alone then.
GENERATIONS = ["generations", "gen_ps1", "gen_ps2", "ps1_menu", "ps3_improved"]
GENERATIONS_ROOMS = {".gen": (0x08B47500, 0x08B499C0), ".gen2": (0x08B5EB94, 0x08B5FDD4), ".gen3": (0x08B2E47C, 0x08B2F208),
                     ".gen4": (0x08B5BF10, 0x08B5C550), ".gen5": (0x08B9E84C, 0x08B9EE80), ".gen6": (0x08B49A60, 0x08B4A038),
                     ".improved": (0x09247B00, 0x09247F00)}
PLAIN_ROOMS = {".ps1menu": GENERATIONS_ROOMS[".gen2"]}     # without Script: Generations
MAP_ROOMS = {".map": (0x08B2F270, 0x08B2FB54), ".mapui": (0x08B54CB8, 0x08B55370)}
IMPROVED_LIST = (0x09247F00, 0x09248E00)                  # Script: Improved of III, ps3_improved.py

LAYOUT_CRC32 = 0x60D8A9F3                     # 08C44000 to 08C446C0, with the change of connect_ps1()
PS1_IMAGE = 0x082D3B80                        # Phantasy Star I, 512 KB, at the same place in both ROMs


# ---- compiling ----


def assemble_z80(source, output):
    result = subprocess.run(["z80asm", "-o", output, source], capture_output=True, text=True, check=False)
    if result.returncode:
        raise RuntimeError(result.stderr)
    with open(output, "rb") as code:
        return code.read()


def compile_menus(full=False, generations=False, script_headers=None):
    """Returns the finished sections and the addresses of all functions and variables."""
    flags = [*FLAGS, "-DGENERATIONS", *script_pack.header_flags(script_headers)] if generations else FLAGS
    script = "link_generations.ld" if generations else "link.ld"
    # object files with names of their own, because the link script puts them elsewhere
    named = ["ps4_travel", "ps2_nei_tools", "dungeon_map", *(GENERATIONS if generations else ("ps1_menu",))]
    with tempfile.TemporaryDirectory() as folder:
        assemble_z80(os.path.join(HERE, "ps1_window.asm"), os.path.join(folder, "ps1_window.bin"))     # hooks_8bit.s includes it
        program = os.path.join(folder, "menus.elf")
        command = ["arm-none-eabi-gcc", *flags, "-Wa,-I," + folder, "-Wl,-T," + os.path.join(HERE, script), "-o", program]
        for name in named:
            command.append(os.path.join(folder, name + ".o"))
            subprocess.run(["arm-none-eabi-gcc", *flags, "-c", "-o", command[-1], os.path.join(HERE, name + ".c")], check=True)
        if generations:
            command.append(os.path.join(HERE, "hooks_generations.s"))
        command += ["-DTARGET_FULL=" + str(int(full)),
                    os.path.join(HERE, "target_entry.s"), os.path.join(HERE, "ps4_target.c"),
                    *(os.path.join(HERE, name) for name in SOURCES if name.removesuffix(".c") not in named), "-lgcc"]
        result = subprocess.run(command, capture_output=True, text=True, check=False)
        if result.returncode or "warning" in result.stderr:
            raise RuntimeError(result.stderr)

        sections = {}
        for name in (".near", ".lists", ".text", ".bank8in", *MAP_ROOMS, *(GENERATIONS_ROOMS if generations else PLAIN_ROOMS)):
            binary = os.path.join(folder, "section")
            subprocess.run(["arm-none-eabi-objcopy", "-O", "binary", "-j", name, program, binary], check=True)
            with open(binary, "rb") as section_file:
                sections[name] = section_file.read()
        listing = subprocess.run(["arm-none-eabi-nm", program], capture_output=True, text=True, check=True).stdout
        fields = [line.split() for line in listing.splitlines()]
        return sections, {name: int(address, 16) for address, _, name in (f for f in fields if len(f) == 3)}


def place_far_texts(rom, rooms, table, script_headers):
    """The texts that had no room behind gen_packed: one after the other through the free rooms (start, end); where a room ends, three
    bytes after the letter 1Fh say where the text goes on, as a number of words from 08000000h.  Then what the people in the towns say, and
    a list of it (struct People in generations.c).  Returns how many bytes they need and how many are left."""
    with open(os.path.join(script_headers or HERE, "gen_far.bin"), "rb") as store:
        data = store.read()
    count, at = int.from_bytes(data[:2], "little"), 2
    if rom.read(table, 4) != struct.pack("<I", count):
        raise ValueError("gen_far.bin and gen_texts.h do not belong together")
    texts, people = [], {}
    for _ in range(count):
        length = int.from_bytes(data[at:at + 2], "little")
        texts.append(data[at + 2:at + 2 + length])
        at += 2 + length
    while at < len(data):
        key, length = struct.unpack_from("<IH", data, at)
        people[key] = data[at + 6:at + 6 + length]
        at += 6 + length
    rooms = [((start + 3) & ~3, end) for start, end in rooms]
    enough = [[start, end] for start, end in sorted(rooms, key=lambda room: (room[1] - room[0], room)) if end - start >= 16]
    places, used, here = [], 0, enough.pop(0) if enough else [0, 0]

    def write(piece):
        nonlocal used
        rom.replace(here[0], rom.read(here[0], len(piece)), piece)
        here[0] += len(piece)
        used += len(piece)

    for text in texts:
        first = True
        while text:
            fits = len(text) <= here[1] - here[0]
            if not fits and here[1] - here[0] < 12:       # not worth a jump
                if not first:
                    raise ValueError("a room ended inside a text")
                here = enough.pop(0) if enough else [0, 0]
                if here == [0, 0]:
                    raise ValueError("no room for the texts of Script: Generations")
                continue
            if first:
                places.append(here[0])
                first = False
            if fits:
                write(text)
                break
            piece, text = text[:here[1] - here[0] - 4], text[here[1] - here[0] - 4:]
            if not enough:
                raise ValueError("no room for the texts of Script: Generations")
            following = enough.pop(0)
            write(piece + b"\x1F" + ((following[0] - 0x08000000) >> 2).to_bytes(3, "little"))
            here = following
    old = rom.read(table, 4 * (count + 1))
    people_list, size = place_people(rom, [here, *enough], people) if people else (0, 0)
    rom.replace(table, old, struct.pack(f"<{count + 1}I", *places, people_list))
    return used + size, here[1] - here[0] + sum(end - start for start, end in enough)


def place_people(rom, rooms, people):
    """What the people in the towns say: each text in one piece, in the smallest room that it fits into.  rooms: [[start, end]], what
    is used is taken off.  Returns where the list is (struct People in generations.c) and how many bytes everything needs."""
    size = 0
    for room in rooms:                                    # the texts before may have ended anywhere, and the list is made of words
        room[0] = min((room[0] + 3) & ~3, room[1])

    def put(data):
        nonlocal size
        fitting = [room for room in rooms if room[1] - room[0] >= len(data)]
        if not fitting:
            raise ValueError("no room for what the people in the towns say")
        room = min(fitting, key=lambda room: (room[1] - room[0], room))
        place, room[0] = room[0], room[0] + len(data)
        rom.replace(place, rom.read(place, len(data)), data)
        size += len(data)
        return place

    head = put(bytes(4 + 8 * len(people)))                # key 0 is the dictionary, and a last row ends the list: the same size
    if head & 3:
        raise ValueError("the list of the people does not begin at a word")
    places = {key: put(data) for key, data in sorted(people.items(), key=lambda item: -len(item[1]))}
    rows = struct.pack("<I", places.pop(0)) + b"".join(struct.pack("<II", key, place) for key, place in places.items()) + struct.pack("<II", 0xFFFF, 0)
    rom.replace(head, bytes(len(rows)), rows)
    return head, size


# ---- storing and connecting ----


def apply(rom, production=False, generations=False, script_headers=None):
    sections, symbols = compile_menus(rom.lane == "STAGE26", generations, script_headers)
    for name, (start, end) in {**MAP_ROOMS, **(GENERATIONS_ROOMS if generations else PLAIN_ROOMS)}.items():
        if len(sections[name]) > end - start:
            raise ValueError(f"{name}: {len(sections[name])} bytes, there is room for {end - start}")
        rom.replace(start, rom.read(start, len(sections[name])), sections[name])
    if generations:                                       # a text of III begins: NAMES was asked here, see hooks_generations.s
        rom.replace(0x080E2236, thumb_call(0x080E2236, 0x08263690), thumb_call(0x080E2236, symbols["ps3_text_hook"]))
    for at, old, name in (
            (0x087FAB52, thumb_call(0x087FAB52, 0x087FE2B4), "begin_hit"),
            (0x087FAB92, bytes.fromhex("08900b98"), "remember_result"),
            (0x087FABF4, bytes.fromhex("30002900"), "end_hit")):
        rom.replace(at, old, thumb_call(at, symbols[name]))
    # LDR r0,[sp,#32] now followed by LSRS r0,r0,#31 instead of CMP r0,#0.
    rom.replace(0x087FABAA, bytes.fromhex("0028"), bytes.fromhex("c00f"))
    rom.replace(0x08806144, arm_branch(0x08806144, 0x08807850, link=True),
                arm_branch(0x08806144, symbols["hit_number"], link=True))
    code = bytearray(sections[".text"])
    kind = symbols["psc_build_kind"] - CODE_START
    if code[kind:kind + 4] != b"TPSC":
        raise ValueError("psc_build_kind is not where it should be")
    if production:
        code[kind] = ord("P")                 # the only byte in which the two kinds of build differ

    # The old cartridge image is not empty, but nothing reads this part (docs/CODE_MAP.md): simply written over.
    if CODE_START + len(code) > CODE_END:
        raise ValueError(f"{len(code)} bytes of menu code do not fit")
    rom.replace(CODE_START, rom.read(CODE_START, len(code)), code)
    rom.place(NEAR_START, sections[".near"], NEAR_END)
    room = FREE_END - LISTS_START             # also old cartridge image; native8 wants its part of it empty
    rom.replace(LISTS_START, rom.read(LISTS_START, room), bytes(room))
    rom.place(LISTS_START, sections[".lists"], LISTS_END)
    colour_list = (CODE_START + len(code) + 3) & ~3
    if colour_list + EFFECT_COLOUR_LIST_SIZE + 10 * len(ENEMY_MOVE_COLOURS) > CODE_END:
        raise ValueError("the list of the moves' colours does not fit behind the menu code")
    code_end = colour_list + mend_enemy_move_colours(rom, colour_list, symbols)

    connect_ps2(rom, symbols)
    connect_ps3(rom, symbols)
    # Extend the generic byte reader's Japanese-name lookup without touching
    # its tightly packed repair room or the party/save names themselves.
    rom.replace(0x092102AC, words(0xE59FF018), arm_branch(0x092102AC, symbols["ps3_compact_name"]))
    connect_ps4(rom, symbols)
    mend_effect_drawings(rom)
    mend_blackout_palettes(rom)
    mend_vibrato(rom, symbols)
    connect_ps1(rom, sections[".bank8in"], generations)
    # the shared pause window (SELECT) has no OPTIONS row for PSII and PSIII any more
    rom.replace(0x08478F84, "b0a50102607f0102", b"\xff" * 8)
    return {"bytes of code": len(code), "bytes left": CODE_END - code_end, "far texts": symbols.get("gen_far"),
            "taken": (CODE_START, code_end),
            "layouts": [symbols.get(name) for name in ("ps1_layout_hook", "ps1_lines_hook", "ps1_layout_copies")]}


def connect_ps2(rom, symbols):
    """Phantasy Star II, Thumb code: hooks_ps2_ps3.s says what each of these calls replaces."""
    calls = {
        "ps2_start_hook": (0x083A7992, "0740002f"),       # START in the pause check, once a frame
        "ps2_text_number_hook": (0x083BB3AE, "2088a080"),
        "ps2_text_address_hook": (0x083BB47A, None),
        "ps2_home_hook": (0x083C6C32, None),
        "ps2_new_party_hook": (0x083B2C08, "0020d060"),
        "ps2_ending_hook": (0x083BFD60, "01360680"),
        "ps2_last_page_hook": (0x083A3EC0, None),
        "ps2_window_hook": (0x083C530A, "0b1a6b62"),
    }
    for name, (at, old) in calls.items():
        rom.replace(at, old or rom.read(at, 4), thumb_call(at, symbols[name]))
    rom.replace(0x083B57B4, words(0x083B5A00), words(symbols["ps2_menu_hook"] & ~1))     # MOV pc: it stays Thumb code
    read_tables_from_ram(rom)


# Instructions of PSII that load the address of the item table (first line to third) and of the shops (last line).
TABLE_USERS = [
    0x083985F6, 0x08399F8C, 0x083B5078, 0x083C140A, 0x083C2C16, 0x083C4826, 0x083C4F9C, 0x083C9970, 0x083CA570,
    0x0839A6B4, 0x083C4C54, 0x083C4E80, 0x083B716C, 0x083BB65E, 0x083B94FC, 0x083C900C, 0x083C9568, 0x083C9D8C,
    0x083C449C, 0x083C8DEA, 0x083C9346,
    0x083B941A, 0x083B947E,
]


def read_tables_from_ram(rom):
    """PSII reads items and shops from the copies in work RAM that ps2_things.c writes.

    The game computes addresses as 08477BD7 - a, with -a as a constant beside the code.  Item table 2276h, shops A450Ah.
    """
    changed = set()
    for user in TABLE_USERS:
        instruction = int.from_bytes(rom.read(user, 2), "little")
        if instruction >> 11 != 0b01001:                  # LDR Rx,[PC,#n]
            raise ValueError(f"{user:08X} does not load a constant")
        constant = ((user + 4) & ~3) + 4 * (instruction & 255)
        if constant in changed:
            continue
        changed.add(constant)
        old = rom.read(constant, 4)
        address = -int.from_bytes(old, "little") & 0xFFFFFFFF
        if 0 <= address - 0x2276 < 16:                    # the first item, or one of its fields
            target = 0x0203C7FF - (address - 0x2276)
        elif address == 0xA450A:
            target = 0x0203C8FF
        else:
            raise ValueError(f"{user:08X} loads {address:X}, which is no table")
        rom.replace(constant, old, words(target - 0x08477BD7))


def connect_ps3(rom, symbols):
    """Phantasy Star III: Thumb code, and an ARM copy of the pause check that runs in fast memory."""
    calls = {
        "ps3_start_hook": (0x0808612E, "58682040"),
        "ps3_enemies_hook": (0x080B34D4, "a06b061c"),     # a battle has got its enemies
        "ps3_ending_hook": (0x08089DB8, None),
    }
    for name, (at, old) in calls.items():
        rom.replace(at, old or rom.read(at, 4), thumb_call(at, symbols[name]))
    rom.replace(0x08C4AD64, "040093e5040010e0", arm_jump(symbols["ps3_start_hook_arm"]))



# The drawings of techniques, skills and combination attacks that need repair: (address, length, CRC32 of what is there,
# what to do).  The same in both ROMs.  They were found by filming every move (docs/HANDOFF.md, battle effects).
EFFECT_DRAWINGS = (
    (0x09338630, 0x1000, 0xA92A151D, "effect"),
    (0x0933A634, 0x0600, 0x581D6BFC, "effect"),
    (0x0933CD44, 0x2400, 0x18FE56CF, "effect"),
    (0x0933F944, 0x2400, 0x9919FBA1, "effect"),
    (0x09342544, 0x0480, 0xEC24759A, "effect"),
    (0x09342AD0, 0x1800, 0xC396E14F, "effect"),
    (0x093456D8, 0x0400, 0xE02F2D97, "effect"),
    (0x093466D8, 0x0800, 0xB25C31AA, "effect"),
    (0x09347AD8, 0x0400, 0xE02F2D97, "effect"),
    (0x093482D8, 0x0800, 0x736F09FD, "effect"),
    (0x09349B18, 0x0040, 0xE35A9F41, "effect"),
    (0x0936317C, 0x3000, 0x0264AA0B, "junk"),
    (0x09388D9C, 0x1800, 0xE8B5D511, "effect"),
    (0x0938ADA4, 0x1800, 0xFFADB40B, "effect"),
    (0x09396CC4, 0x1C00, 0xB1D366CC, "effect"),
    (0x093998C4, 0x4800, 0x380801D6, "effect"),
    (0x093A30DC, 0x0800, 0xC9D00037, "effect"),
    (0x093A60DC, 0x1800, 0x71A6EE53, "effect"),
    (0x093A98EC, 0x0C00, 0x76AA2E01, "effect"),
    (0x093AA6F4, 0x1000, 0xA027DB98, "effect"),
    (0x093ABEF4, 0x0800, 0x70059834, "effect"),
    (0x093ACEF4, 0x0800, 0xC55FE2EE, "effect"),
    (0x093ADEF4, 0x0800, 0x6EAF9E98, "effect"),
    (0x093AEEF4, 0x0800, 0xA7314F33, "effect"),
    (0x093AFEF4, 0x0800, 0xACE63BCE, "effect"),
    (0x093B16F4, 0x0800, 0xACE63BCE, "effect"),
    (0x093B36F4, 0x0800, 0xACE63BCE, "effect"),
    (0x093B6EF4, 0x1000, 0xEEB64D4F, "junk"),
    (0x093B96F4, 0x3000, 0x92A6E177, "junk"),
    (0x093BCF1C, 0xD000, 0xB1B2C0DA, "effect"),
    (0x093C9F38, 0x1800, 0x60CE4C03, "effect"),
    (0x093CBF38, 0x0800, 0x6DCF5D4F, "effect"),
    (0x093CCF40, 0x3000, 0x97DCFD04, "effect"),
    (0x093D0B48, 0x0C00, 0x46FB2D7E, "effect"),
    (0x093D1B48, 0x0400, 0x7CA7521F, "effect"),
    (0x093D2348, 0x0400, 0x7CA7521F, "effect"),
    (0x093D2F54, 0x1000, 0xA30F9F10, "effect"),
    (0x093D4754, 0x0800, 0x48CAB063, "effect"),
    (0x093D5754, 0x0800, 0x48CAB063, "effect"),
    (0x093D6754, 0x0800, 0x5F7FC4D4, "effect"),
    (0x093D6F54, 0x0C00, 0x2ECB3BE6, "junk"),
    (0x093D7B54, 0x0400, 0x1CEDFABE, "effect"),
    (0x093D8354, 0x0400, 0x1CEDFABE, "effect"),
    (0x093D8B54, 0x0400, 0x1CEDFABE, "effect"),
    (0x093D9B60, 0x2000, 0xBE2826D5, "effect"),
    (0x093DCB68, 0x1000, 0xF684E8F5, "effect"),
    (0x093DDF68, 0x0800, 0x2FF27AD6, "effect"),
    (0x093DEB68, 0x0C00, 0xFE2C6BB8, "effect"),
    (0x093E0B68, 0x0C00, 0x0104E07A, "effect"),
    (0x093E1B68, 0x0800, 0x2FF27AD6, "effect"),
    (0x093E2768, 0x0C00, 0xFE2C6BB8, "effect"),
    (0x093E4B68, 0x0800, 0xA957FCCC, "effect"),
    (0x093E5768, 0x0800, 0x2FF27AD6, "effect"),
    (0x093E6368, 0x0C00, 0xFE2C6BB8, "effect"),
    (0x093E8B78, 0x0400, 0x253445DD, "effect"),
    (0x093E9378, 0x0800, 0x2FF27AD6, "effect"),
    (0x093E9F78, 0x0C00, 0xFE2C6BB8, "effect"),
    (0x093ECF78, 0x0800, 0x2FF27AD6, "effect"),
    (0x093EDB78, 0x0C00, 0xFE2C6BB8, "effect"),
    (0x093EF778, 0x8800, 0xFA9B4A67, "effect"),
    (0x093F878C, 0x3C00, 0xD3C73553, "effect"),
    (0x093FC78C, 0x0400, 0x0BECD944, "effect"),
    (0x093FD28C, 0x3900, 0xBE2BB052, "effect"),
    (0x09400F8C, 0x0400, 0x32CA3360, "effect"),
    (0x0940180C, 0x0700, 0x48FEB44E, "effect"),
    (0x09401F8C, 0x0080, 0x8A63434B, "effect"),
    (0x09406CB0, 0x0800, 0xCC61043D, "swap"),
    (0x094084B4, 0x0800, 0xA96A3299, "effect"),
    (0x094094B4, 0x0800, 0xA96A3299, "effect"),
    (0x0940ACB4, 0x1800, 0x8B52A475, "effect"),
    (0x0940F4BC, 0x2800, 0xEA707A6D, "effect"),
    (0x09413CC4, 0x0800, 0x38632045, "effect"),
    (0x09414CC8, 0x4000, 0x4C783451, "effect"),
    (0x094290E8, 0x0C00, 0x5598173F, "effect"),
    (0x0942A4F0, 0x1000, 0xC775CB40, "effect"),
    (0x09434508, 0x4000, 0x1C06AF80, "effect"),
    (0x09438D14, 0x2000, 0x3CD61708, "effect"),
    (0x0943BD20, 0x2000, 0x456AB0D1, "effect"),
    (0x0943ED28, 0x4800, 0x2AFDDE4E, "effect"),
    (0x09443534, 0x3000, 0xB8FCCE46, "effect"),
    (0x09447D40, 0x2000, 0x8EB28411, "effect"),
    (0x09449D40, 0x1000, 0x48178194, "junk"),
    (0x0944AD40, 0x3000, 0x779BBC8E, "effect"),
    (0x094541A8, 0x1000, 0x97246BC0, "effect"),
    (0x094559A8, 0x1000, 0x97246BC0, "effect"),
    (0x094571A8, 0x1800, 0xB9FB2FD4, "effect"),
    (0x094591A8, 0x5800, 0x26CC52C3, "effect"),
    (0x0945F1A8, 0x0400, 0x5A4B2331, "effect"),
    (0x0945FDA8, 0x0400, 0x5A4B2331, "effect"),
    (0x094609A8, 0x0400, 0x5A4B2331, "effect"),
    (0x094619A8, 0x0800, 0x7C010DBA, "effect"),
    (0x094625A8, 0x0800, 0x7C010DBA, "effect"),
    (0x094631A8, 0x0C00, 0x7C9ECBF0, "effect"),
    (0x094659C4, 0x0400, 0xD4BF6B09, "effect"),
    (0x0946AE1C, 0x0C00, 0x5F5C95CB, "effect"),
    (0x0959C770, 0x1000, 0xF91D5918, "effect"),
    (0x0959E780, 0x1000, 0x65AB4EE7, "effect"),
)


def mend_effect_drawings(rom):
    """Two faults in the drawings of Phantasy Star IV's battle moves.

    "effect" and "junk": their brightest dots are stored as colour 1, which the original fills with white while a move is drawn; the
    colour bank used here has black there and white in colour 15.
    "junk": frames that run on into other data; only their drawn tiles are changed (ps4_effects.c hides the rest).
    "swap": one shape of Posibolt has black and white exchanged.
    """
    effect_colours = {0, 1, 10, 11, 12, 13}
    for address, length, crc32, kind in EFFECT_DRAWINGS:
        drawing = bytearray(rom.read(address, length))
        if zlib.crc32(drawing) != crc32:
            raise PatchError(f"{address:08X}: not the drawings expected here")
        new_colour = {1: 15, 2: 1} if kind == "swap" else {1: 15}
        for tile in range(0, length, 32):
            colours = {c for byte in drawing[tile:tile + 32] for c in (byte & 15, byte >> 4)}
            if kind != "swap" and not colours <= effect_colours:
                continue
            for at in range(tile, tile + 32):
                low, high = drawing[at] & 15, drawing[at] >> 4
                drawing[at] = new_colour.get(low, low) | new_colour.get(high, high) << 4
        rom.replace(address, rom.read(address, length), drawing)


# The battle moves' drawings get their colours 10..13 from the list of the routine at 08AD8220: 10 bytes for one drawing (number,
# which of the four, four colours), 0FFh at the end.  There is no room behind the list, so a longer copy goes behind the menu code.
EFFECT_COLOUR_LIST, EFFECT_COLOUR_LIST_SIZE, EFFECT_COLOUR_LIST_CRC32 = 0x09350000, 191, 0x70B7D839
EFFECT_COLOUR_LIST_POINTER = 0x08AD8478

# The enemies' moves: drawing number -> the colours that the original's attack routine writes into the third line while the move is
# drawn (EnemyAttack_*: "lea Palette_Line_3", move.w #colour,$14..$1A).  Without them ice, fire and light were drawn black.
# None: leave the colour as it is.
# ENEMY_MOVE marks these entries for ps4_move_colours (hooks_ps4.s), which makes their brightest dots white.
ENEMY_MOVE = 0x80
ENEMY_MOVE_COLOURS = {
    35: (0x6CE, 0x28E, 0x24C, 0x008),  # CommndBall, skill 25
    49: (0x6CE, 0x28E, 0x24C, 0xEEE),  # Debugger, skill 31
    56: (0xEC6, 0xEA0, 0xE60, 0xEEE),  # CrminHeads, skill 34
    75: (0xEE6, 0xEA2, 0xC60, 0xC22),  # FrostSaber, skill 46
    79: (0xEE8, 0xEA0, 0xC60, 0xC00),  # BloodSaber, skill 47
    85: (0xCAC, 0xA6A, 0x848, 0xEEE),  # FlattrPlnt, skill 51
    87: (0xCAC, 0xA6A, 0x848, 0xEEE),  # FlyScreamr, skill 52
    88: (0xAE0, 0x6A0, 0x260, 0xEEE),  # TechPlant, skill 42
    89: (0xEE6, 0xEA2, 0xC60, 0xC22),  # TechPlant, skill 46
    92: (0xECA, 0xEA8, 0xE86, 0xE64),  # SandWorm, skill 56
    95: (0x6CE, 0x28E, 0x02C, 0xEEE),  # Ripper, skill 33
    98: (0xCAC, 0xA6A, 0x848, 0xEEE),  # Piercer, skill 51
    101: (0xCAC, 0xA6A, 0x848, 0xEEE),  # TwinArms, skill 60
    102: (0xCAC, 0xA6A, 0x848, 0xEEE),  # TwinArms, skill 61
    109: (0xEEE, 0xEC6, 0xE80, 0xEEE),  # HewGilla, skill 63
    114: (0xEE8, 0xCA4, 0x860, 0xEEE),  # KingSaber, skill 66
    117: (0xEE6, 0xEA2, 0xC60, 0xC22),  # TechUser, skill 64
    118: (0x6CE, 0x28E, 0x24C, 0x008),  # TechUser, skill 68
    120: (0xEE8, 0xEA0, 0xE60, 0xC40),  # TechMaster, skill 62
    125: (0xEE6, 0xEA2, 0xC60, 0xC22),  # DarkWitch, skill 46
    127: (0x6CE, 0x28E, 0x24C, 0x008),  # DarkWitch, skill 72
    129: (0xEE6, 0xEA0, 0xC40, 0x000),  # ShadMirage, skill 74
    131: (0xCE8, 0x8A4, 0xEEE, 0xEEE),  # Haunt, skill 76
    132: (0x246, 0x468, 0xEEE, 0x024),  # Haunt, skill 77
    135: (0xA20, 0xE60, 0xEEE, 0x200),  # Spector, skill 78
    138: (0xAAA, 0x666, 0x444, 0x222),  # ChaosSorcr, skill 75
    139: (0x246, 0x468, 0x68A, 0x024),  # ChaosSorcr, skill 77
    140: (0xAAA, 0x888, 0x666, 0x444),  # ChaosSorcr, skill 79
    142: (0x6CE, 0x28E, 0x24C, 0x008),  # ChaosSorcr, skill 90
    144: (0xA20, 0xE60, 0xEA0, 0x200),  # Illusionst, skill 78
    146: (0xAAA, 0x666, 0x444, 0x222),  # Illusionst, skill 81
    176: (0xAAA, 0x888, 0x666, 0x444),  # SaLews, skill 79
    177: (0xEC6, 0xE80, 0xE60, 0xC00),  # SaLews, skill 82
    179: (0x6CE, 0x28E, 0x24C, 0x008),  # SaLews, skill 90
    180: (0xEE6, 0xEA2, 0xC60, 0xC22),  # DElmLars, skill 46
    181: (0xCCC, 0xAAA, 0x888, 0x666),  # DElmLars, skill 53
    186: (0x6CE, 0x28E, 0x24C, 0x008),  # LeFawGan, skill 72
    191: (0x6CE, 0x28E, 0x24C, 0x008),  # ReFaze, skill 94
}


def mend_enemy_move_colours(rom, address, symbols):
    """Writes the longer list at "address", turns the routine to it and calls it through ps4_move_colours.  Returns the bytes used."""
    old = rom.read(EFFECT_COLOUR_LIST, EFFECT_COLOUR_LIST_SIZE)
    if zlib.crc32(old) != EFFECT_COLOUR_LIST_CRC32:
        raise PatchError(f"{EFFECT_COLOUR_LIST:08X}: not the colour list expected here")
    listed = {old[at] for at in range(0, len(old) - 1, 10)}
    table = bytearray(old[:-1])
    levels = (0, 4, 9, 13, 18, 22, 27, 31)
    for drawing, colours in ENEMY_MOVE_COLOURS.items():
        if drawing in listed:
            raise PatchError(f"drawing {drawing} has colours already")
        mask = sum(1 << k for k, colour in enumerate(colours) if colour is not None)
        gba = [0 if c is None else levels[c >> 1 & 7] | levels[c >> 5 & 7] << 5 | levels[c >> 9 & 7] << 10 for c in colours]
        table += struct.pack("<BB4H", drawing, mask | ENEMY_MOVE, *gba)
    table.append(0xFF)
    rom.replace(address, rom.read(address, len(table)), table)
    rom.replace(EFFECT_COLOUR_LIST_POINTER, words(EFFECT_COLOUR_LIST), words(address))
    rom.replace(0x087FF124, words(0x08AD8220), words(symbols["ps4_move_colours"]))
    return len(table)


def mend_blackout_palettes(rom):
    """Holocaust and Black Hole on a black screen: no more white speckles around the enemy.

    Their 27 palettes write the original's effect colours into the background's second bank, but the battle picture here
    keeps the backdrop's rocks in that bank.  The slots the rocks use (1, 3-9, 12, 13) stay black.
    """
    address, length = 0x08C62A88, 0xC60
    area = bytearray(rom.read(address, length))
    if zlib.crc32(area) != 0x5BB1549E:
        raise PatchError(f"{address:08X}: not the palettes expected here")
    palettes = 0
    for at in range(0, length - 31, 2):
        colours = struct.unpack_from("<16H", area, at)
        if colours[2] == 0 and colours[3] and len(set(colours[3:10])) == 1 and colours[14:] == (0x3400, 0x349F):
            for slot in (1, 3, 4, 5, 6, 7, 8, 9, 12, 13):
                struct.pack_into("<H", area, at + 2 * slot, 0)
            palettes += 1
    if palettes != 27:
        raise PatchError(f"{palettes} effect palettes instead of 27")
    rom.replace(address, rom.read(address, length), area)


def mend_vibrato(rom, symbols):
    """Phantasy Star IV's music: vibrato swings as far below the note as above it again.

    The original's sound driver starts a vibrato with half its number of steps, so that the swing is centred on the note, and
    uses the full number from the first turn on.  The player here kept the half: every vibrato only went upwards, about half
    as far and twice as fast (heard most in the horns of "Ooze").  The vibrato command now stores the full number (08868644:
    two instructions change places, the half goes into the running counter), and both places that start a note halve it
    (hooks_ps4.s, ps4_vibrato_first).  tests/test_psiv_music.py watches one voice swing.
    """
    rom.replace(0x08868644, "a000a0e14d00c4e5", bytes.fromhex("4d00c4e5a000a0e1"))     # store all, then halve
    for at in (0x08868E60, 0x08868ED4):                                                # instead of STRB r3,[r4,#78]
        rom.replace(at, "4e30c4e5", arm_branch(at, symbols["ps4_vibrato_first"], link=True))


def connect_ps4(rom, symbols):
    """Phantasy Star IV, ARM code: hooks_ps4.s says what each of these places does."""
    # The field loop runs from fast memory (09EEC0B0 is loaded to 03000000).  The jump goes through three free words of it.
    free_words = 0x09EED1A4
    rom.replace(free_words, words(0xE1A00000, 0xE1A00000, 0xE1A00000), arm_jump(symbols["ps4_idle_hook"]) + words(0xE1A00000))
    rom.replace(0x09EED2A0, "800011e3", arm_branch(0x09EED2A0, free_words, link=True))

    # SELECT opens the window with CONTINUE and QUIT everywhere: behind the loop that waits for a picture stands LDR PC,=080462AC
    rom.replace(0x08CB0024, words(0x080462AC), words(symbols["ps4_wait_hook"]))

    # the START menu, its DEBUG row, the list of tools when it opens and when it comes back
    rom.replace(0x0885BE14, "271811ea", arm_branch(0x0885BE14, symbols["ps4_menu_hook"]))
    rom.replace(0x08CA1F8C, "f61d00eb", arm_branch(0x08CA1F8C, symbols["ps4_window_pad"], link=True))
    rom.replace(0x0885BE58, "183611eb", arm_branch(0x0885BE58, symbols["ps4_first_hook"], link=True))
    rom.replace(0x0885BF98, "657bffeb", arm_branch(0x0885BF98, symbols["ps4_debug_hook"], link=True))
    rom.replace(0x0885CC98, "77d8ffeb", arm_branch(0x0885CC98, symbols["ps4_back_hook"], link=True))
    # The game's battle tools (any enemy, boss, vehicle, random) began by making a level 60 team.  They leave the party as it
    # is now: the PARTY page sets it up (ps4_party.c).
    for at in (0x0885C3B0, 0x0885C4D0, 0x0885C54C, 0x0885C6F4):
        rom.replace(at, arm_branch(at, 0x088615C4, link=True), words(0xE1A00000))
    rom.replace(0x08869DF8, b"ALL 153 SOURCE ENEMIES", b"ALL 153 ENEMIES".ljust(22, b"\0"))    # a word for developers

    # The options page reads the address of "begin a picture" (088532FC) from its table of constants.  It stands at another
    # address in each ROM; it is found by the constant 088280AC, "show the picture", 14h further on.
    show_picture = rom.find_once(words(0x088280AC), start=0x09200000)
    rom.replace(show_picture - 0x14, words(0x088532FC), words(symbols["ps4_options_hook"]))
    options_call = show_picture + 0x64
    rom.replace(options_call, words(0xEBFFFDE6), arm_branch(options_call, symbols["ps4_options_menu_hook"], link=True))

    rom.replace(0x08828638, "586042e2012042e2", arm_jump(symbols["ps4_letter_hook"]))
    rom.replace(0x0880B1CC, words(0x0904FF14), words(symbols["ps4_scene_hook"]))

    # a drawing has been copied to sprite memory: speckled tiles behind a few effects are emptied there (ps4_effects.c)
    rom.replace(0x0904DBE0, "e20300eb", arm_branch(0x0904DBE0, symbols["ps4_effect_copy_hook"], link=True))
    rom.replace(0x087F9930, "00f058f8", thumb_call(0x087F9930, symbols["ps4_after_copy"]))

    # battles: ps4_battle.c
    rom.replace(0x08843CC4, "010000e0060044e5", arm_jump(symbols["ps4_cure_hook"]))
    old_shield_routine, old_experience_routine = rom.by_lane((0x0922C5E4, 0x0922C448), (0x0924EBE4, 0x0924EA48))
    rom.replace(0x08842658, arm_branch(0x08842658, old_shield_routine, link=True), arm_branch(0x08842658, symbols["ps4_shield_hook"]))
    rom.replace(0x08836420, arm_branch(0x08836420, old_experience_routine, link=True),
                arm_branch(0x08836420, symbols["ps4_experience_hook"], link=True))
    rom.replace(0x09271ECC, arm_branch(0x09271ECC, 0x088362D8, link=True), arm_branch(0x09271ECC, symbols["ps4_results_hook"], link=True))


def connect_ps1(rom, bank_function, generations=False):
    """Phantasy Star I: Z80 code writes a bank number from 60h to 7Eh, and hooks_8bit.s calls the C part."""
    old_function = "1c109fe51c309fe5002091e5081091e5001701e0010082e0020951e3010083301eff2fe13477000304400002"
    # the new function uses two constants of its neighbours
    if rom.read(0x086CF2D0, 4) != words(0x03007734) or rom.read(0x086CF2DC, 4) != words(0x02004004):
        raise ValueError("the constants of the bank function have moved")
    rom.replace(BANK_FUNCTION, old_function, bank_function)

    place_ps1_hooks(rom, True)
    jumps = (                                 # place in the image, old and new instructions
        (0x0798, "2102c23608", "cdb7640000"),             # the prologue is over
        (0x0C91, "3a04c2", "cdb57f"),
        (0x6984, "3a04c2", "cdb57f"),                    # dungeon movement loop                     # the buttons in the field
        (0x1851, "fd360501", "cdec5d00"),                 # somebody joins
        (0x1D47, "cd4130", "cda945"),                     # the menu has opened
        (0x3CB8, "3e1e32ffffc35b99", "c3a864ffffffffff"), # Options in the menu
        (0x4895, "3e0132f5c2", "cdb6450000"),             # the staff roll begins
    )
    if generations:                                       # other words for the people in the towns: gen_ps1.c
        jumps += ((0x3982, "f53e1e", "c3df48"), (0x3915, "e53e1a", "c3c73f"),         # a text begins; its next letter
                  # the menu has the row Talk: how many rows (ps1_menu.c says it), what was chosen, drawn again, closed
                  (0x1D56, "3e05326ec2", "0000000000"), (0x1D63, "21b833cd1201cd0c38", "cdbd59cd0c38cdb145"),
                  (0x1D82, "cd1838", "cd7669"))
    for place, old, new in jumps:
        rom.replace(PS1_IMAGE + place, old, new)

    # The native routine for the layout of its windows spreads the rows of the Options window.  It knew that window by the
    # word "Walk"; now the frame is enough (two branches become NOP).
    rom.replace(0x08C44162, "15d1", "c046")
    rom.replace(0x08C4416C, "10d1", "c046")


def lay_out_longer_menu(rom, rooms, hooks):
    """Phantasy Star I with the row Talk: seven rows with space between them, as the six of the game.

    The collection looks for the menu's window in the picture memory: its corners in lines 1 and 8, "Sta" and "Op" in between.  If it is
    there, 08C44000 spreads the rows over lines 1 to 14, shows the picture and puts everything back; 08C445B8 sets the height of the lines.
    Both know that window only.  So there is a copy of both for a window that ends in line 9 and is spread over lines 1 to 16; the hooks
    (hooks_generations.s) look which of them is needed.  The routine keeps lines 1 to 14 and puts them back; the hook does that with lines
    15 and 16.  Returns what is left of the rooms (start, end)."""
    start, end, line = 0x08C44000, 0x08C446C0, 0x40
    code = bytearray(rom.read(start, end - start))
    if zlib.crc32(code) != LAYOUT_CRC32:
        raise PatchError(f"{start:08X}: not the layout of I's menu")

    def change(at, old, new):
        at, size = at - start, 4 if old > 0xFFFF else 2
        if int.from_bytes(code[at:at + size], "little") != old:
            raise PatchError(f"{at + start:08X}: not {old:X}")
        code[at:at + size] = new.to_bytes(size, "little")

    change(0x08C44430, 0x02003A06, 0x02003A06 + line)     # the lower corners stand a line lower
    change(0x08C441E0, 0x2A0E, 0x2A10)                    # CMP r2,#14: lines 2 to 13 have the rows
    change(0x08C441E8, 0x2286, 0x2286 + 18)               # the lower edge: from here, nine cells for each line,
    change(0x08C445AC, 0x02003B84, 0x02003B84 + 2 * line)                                       # to line 14
    change(0x08C442D2, 0x290E, 0x2910)                    # when the menu is gone: lines 1 to 14 are drawn again
    change(0x08C4435A, 0x9A1B, 0x9A1C)                    # which cells are in front: line 14 as line 8 was
    change(0x08C4437C, 0x2A0E, 0x2A10)
    change(0x08C443B4, 0x290E, 0x2910)
    change(0x08C443DC, 0x2A0B, 0x2A0D)
    change(0x08C4448A, 0x2A0E, 0x2A10)
    change(0x08C44688, 0x02003B86, 0x02003B86 + 2 * line) # and the lower corner for the second one

    rooms = sorted(((first + 3) & ~3, last) for first, last in rooms)
    place = min((room for room in rooms if room[1] - room[0] >= len(code)), key=lambda room: room[1] - room[0], default=None)
    if not place:
        raise ValueError("no room for the layout of I's menu")
    rom.replace(place[0], rom.read(place[0], len(code)), code)
    for at, old, hook in ((0x0807CA04, start, hooks[0]), (0x086DAA50, start, hooks[0]), (0x08C400A4, 0x08C445B8, hooks[1])):
        rom.replace(at, words(old | 1), words(hook | 1))
    rom.replace(hooks[2], words(0), words(place[0] | 1))
    rom.replace(hooks[2] + 4, words(0), words(place[0] + 0x5B8 | 1))
    return [room for room in rooms if room != place] + [(place[0] + len(code), place[1])]


def place_ps1_hooks(rom, generations=False):
    """Pieces of Z80 code in unused bytes (FFh) of banks 0 and 1, see ps1_hooks.asm.  A block marked GENERATIONS takes the place of
    the first part of another one."""
    with open(os.path.join(HERE, "ps1_hooks.asm"), encoding="ascii") as source:
        head, *blocks = re.split(r"^;@ ", source.read(), flags=re.M)
    with tempfile.TemporaryDirectory() as folder:
        for block in blocks:
            title, body = block.split("\n", 1)
            place, room, *only = title.split()
            if only and not generations:
                continue
            path = os.path.join(folder, "hook.asm")
            with open(path, "w", encoding="ascii") as hook:
                hook.write(head + body)
            code = assemble_z80(path, os.path.join(folder, "hook.bin"))
            if len(code) > int(room):
                raise ValueError(f"the hook at {place} has {len(code)} bytes, there is room for {room}")
            at = PS1_IMAGE + int(place, 16)
            if only:
                code = code.ljust(int(room), b"\xff")
                rom.replace(at, rom.read(at, len(code)), code)
            else:
                rom.replace(at, b"\xff" * len(code), code)
