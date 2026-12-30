"""Phantasy Star IV: repairs of the options ENEMIES, BUG FIXES, CUT CONTENT and NAMES, of the letters in its menus, and of ticks in
the sound.

What each option does and how it was checked: docs/OPTIONS.md.  The assembler files explain themselves.
"""
import os
import struct
import zlib

from rompatch import arm_branch, assemble, words

HERE = os.path.dirname(os.path.abspath(__file__))

# Empty places for the new pieces.  They held the first FM engine, which nothing has used since R4.
ROOM_A, ROOM_A_END = 0x0920DA60, 0x0920DC20
ROOM_B, ROOM_B_END = 0x0920DD30, 0x0920DF90
OLD_FM_CODE = {ROOM_A: (ROOM_A_END, 0xD646352C), ROOM_B: (ROOM_B_END, 0xB6B96A59)}     # end, check sum


def apply(rom):
    clear_old_fm_code(rom)
    repair_difficulty(rom)
    repair_battle_hooks(rom)
    repair_cut_content(rom)
    repair_line_breaks(rom)
    repair_names(rom)
    repair_wren(rom)
    repair_letters(rom)
    repair_tool_pages(rom)
    repair_sound_blocks(rom)
    repair_dirty_tile_queue(rom)
    be_black_while_drawing(rom)
    repair_second_new_game(rom)


def be_black_while_drawing(rom):
    """The picture is off while a menu closes or a map is loaded.  "Off" in the display register is 80h, and that shows a white screen: 5
    frames after each menu, 13 to 60 on the way to another map.  The original is black there.  With no layer at all, 0, the screen has
    the colour behind everything.  Each STRH stores its own address register instead: 04000000h & FFFFh = 0.
    Fights are different: in the original they begin with a white screen, and so they do here (window/map_tiles.c).

    On some maps that colour is green or grey.  So the way to another map (088080E4) and the routine that
    makes the picture of a map, also behind a menu that closes (0880AF70 to 0880B188), darken everything until the picture is ready.
    """
    for at, old in ((0x0880013C, 0xE1C010B0), (0x08800218, 0xE1C980B0), (0x08809238, 0xE1C010B0), (0x08809490, 0xE1C010B0),
                    (0x0880AF8C, 0xE1C010B0), (0x088186D8, 0xE1C010B0), (0x0882792C, 0xE1C010B0), (0x08829B28, 0xE1C020B0),
                    (0x08851BFC, 0xE1C010B0),
                    (0x086CEB60, 0xE1C120B0)):             # the last one: the engine of I and Gaiden
        base = old >> 16 & 15
        rom.replace(at, struct.pack("<I", old), struct.pack("<I", old & ~0xF000 | base << 12))

    bright = 0x0920DAB0
    rom.place(bright, words(0xE3A0C000,                    # MOV R12,#0      nothing is darkened any more
                            0xE1C0C5B4, 0xE1C0C5B0,        # STRH R12,[R0,#54h] / STRH R12,[R0,#50h]
                            0xE1C010B0, 0xE12FFF1E), 0x0920DAD0)                 # STRH R1,[R0] / BX LR
    for at, old, new in ((0x0880AF80, 0xE3A01080, 0xE3A010FF),                                           # R1 = FFh
                         (0x0880AF94, 0xE1C744B8, 0xE1C714B8), (0x0880AFA4, 0xE1C744BC, 0xE1C714BC)):    # goes to 50h and 54h
        rom.replace(at, words(old), words(new))
    # The same where the game begins, with the first colour.  The new code stands in place of a red screen that nothing leads to any more,
    # see repair_second_new_game().
    old_screen = 0x08801E5C
    rom.replace(old_screen, words(0xE3A01050, 0xE3A02003, 0xE3A00000, 0xE3811301),
                words(0xE1C990B0, 0xE3A0C405, 0xE1CC90B0, 0xE12FFF1E))   # STRH R9,[R9] / MOV R12,#05000000h / STRH R9,[R12] / BX LR
    rom.replace(0x08800250, words(0xE1C980B0), arm_branch(0x08800250, old_screen, link=True))
    # The way to another map.  Two other places lead into the middle of it, with 0 or 1 in R0 and the flags: both have to stay.
    dark_way = old_screen + 16
    rom.replace(dark_way, words(0xE3822B01, 0xE1C100B0, 0xE1C100B4, 0xE3A01301, 0xE1C120B0),
                words(0xE3A0C0FF, 0xE1C1C5B4, 0xE1C1C5B0,  # MOV R12,#FFh / STRH R12,[R1,#54h] / STRH R12,[R1,#50h]
                      0xE1C110B0, 0xE12FFF1E))             # STRH R1,[R1] / BX LR
    rom.replace(0x088080E4, words(0xE1C160B0), arm_branch(0x088080E4, dark_way, link=True))
    rom.replace(0x0880B188, words(0xE1C010B0), arm_branch(0x0880B188, bright, link=True))


def repair_second_new_game(rom):
    """START on the title after a lost fight stopped the game with a red screen.

    Before the opening, the GBA version compares a check sum of ten pieces of work RAM with the one that they have after power-on, and
    stops if it is another.  After a lost fight it is: the routines for the three chests of CUT CONTENT (F126, F12A, F134) and for the
    visited part of the World Map (F180) have run once more while the game went back to the title.  Everything else is as after power-on,
    and these routines run again in the new game anyway.  So the game goes on now, whatever the check sum is.
    """
    rom.replace(0x08801AE0, struct.pack("<I", 0x1A0000DD), struct.pack("<I", 0xE1A00000))

    # Map 13h, the first one, has the same kind of check for all its tiles and colours, each time that somebody enters it.  It never
    # needs one, and the way in takes several frames less without it.
    rom.replace(0x088081BC, words(0x1A000039), words(0xEA000039))


def option_reader(rom):
    """The routine that tells the value of an option; r0 = 0: BUG FIXES."""
    return rom.by_lane(0x0922BA00, 0x0924E000)


def clear_old_fm_code(rom):
    for start, (end, check_sum) in OLD_FM_CODE.items():
        old = rom.read(start, end - start)
        if zlib.crc32(old) != check_sum:
            raise ValueError(f"{start:08X} does not hold the old FM code")
        rom.replace(start, old, bytes(end - start))


def repair_difficulty(rom):
    """ENEMIES: the first difficulty routine also changed the party.

    It wrapped the loader of the party's battle records, so Easy halved the heroes' HP and Expert doubled them.  Enemies have
    a routine of their own (08C1B634); the two calls for the party go straight to the loader again.
    """
    wrapped_loader = rom.by_lane(0x0922C490, 0x0924EA90)
    loader = 0x08836AA4
    for call in (0x0882FD68, 0x0882FDB8):
        rom.replace(call, arm_branch(call, wrapped_loader, link=True), arm_branch(call, loader, link=True))


def repair_battle_hooks(rom):
    """BUG FIXES: two hooks destroyed a register that their surroundings still need.  A third one is in ingame/hooks_ps4.s."""
    hooks = {".j1": 0x088434E4, ".j2": 0x0884372C}
    old_targets = rom.by_lane((0x0922C604, 0x0922C610), (0x0924EC04, 0x0924EC10))
    parts = assemble(os.path.join(HERE, "psiv_battle_hooks.s"), {**hooks, ".new9": ROOM_A}, {"OPTGET": option_reader(rom)})
    for (section, at), old_target in zip(hooks.items(), old_targets):
        rom.replace(at, arm_branch(at, old_target, link=True), parts[section])
    rom.place(ROOM_A, parts[".new9"], ROOM_A_END)


def repair_cut_content(rom):
    """CUT CONTENT: the three restored things came twice, and were called NOTHING."""
    # Closing the options dropped MAP, BLD-AXE and SPIRAL straight into the bag, every time they were not carried, on top of
    # the three restored chests.  Now only the chests hold them: the branch around the gift is always taken.
    gift = rom.by_lane(0x0922BEC8, 0x0924E4C8)
    rom.replace(gift, "0e01000a", "0e0100ea")

    def letters(name):
        """A name in the numbers of the native tables: A = 1 ... Z = 26, 31h = the hyphen."""
        return bytes(0x31 if letter == "-" else ord(letter) - 64 for letter in name)

    # the table for EQUIP, STATE and the lists in battle: twelve bytes per thing, FE ends the name
    for thing, name in ((0x1B, "BLD-AXE"), (0x7B, "SPIRAL"), (0x8C, "MAP")):
        at = 0x08CC1B2C + 12 * thing
        old = rom.read(at, 12)
        if old[:8] != letters("NOTHING") + b"\xfe":
            raise ValueError(f"thing {thing:02X} is not called NOTHING")
        rom.replace(at, old, (letters(name) + b"\xfe").ljust(12, b"\0"))

    # the table for the shops, stored backwards with one FF after each name; other letters, the same length
    nothing = bytes((14, 15, 20, 8, 9, 14, 7))
    for first_letter, name in ((0x088FC5E2, b"\x02\x0c\x04\x3c\x01\x18\x05"),
                               (0x088FC1F5, b"\x13\x10\x09\x12\x01\x0c\0"),
                               (0x088FC155, b"\x0d\x01\x10\0\0\0\0")):
        rom.replace(first_letter - 7, b"\xff" + nothing[::-1], b"\xff" + name[::-1])


def repair_line_breaks(rom):
    """NAMES: with the longer names five lines of dialogue grew to 33 letters; the window holds 32.

    One English line always had 33.  The last letter fell onto a line of its own.  The repair moves the line break (FC) or
    page break (FD) to another blank (0).  It is added to the lists of corrections that every bank of dialogue has: place
    (16 bits), length, old byte, new byte.  An entry of the bank table: two check sums, start and end of the list.
    """
    bank_table = 0x090536C0
    moves = {                                             # bank: new check sum, (new place, kind of break, old place)
        12: (0x560105BF, [(0x1641, 0xFD, 0x1647)]),
        13: (0xB940AD14, [(0x0CF3, 0xFC, 0x0CF9), (0x0D13, 0xFD, 0x0D17), (0x0DF6, 0xFC, 0x0E00)]),
        25: (0x4ED0475D, [(0x0EE0, 0xFC, 0x0EDA)]),
        26: (0xEB14EF08, [(0x092A, 0xFC, 0x0933), (0x094B, 0xFD, 0x0952), (0x0968, 0xFC, 0x0970)]),
        36: (0x872BAF54, [(0x1278, 0xFC, 0x1283), (0x1293, 0xFD, 0x12A4), (0x12B3, 0xFD, 0x12C0)]),
    }
    rooms = [[0x0920DAD0, ROOM_A_END], [ROOM_B + 0x1E8, ROOM_B_END]]          # behind the code that is placed there

    for bank in sorted(moves, reverse=True):
        new_sum, breaks = moves[bank]
        entry = bank_table + 16 * bank
        first_sum, _old_sum, start, end = struct.unpack("<4I", rom.read(entry, 16))
        corrections = rom.read(start, end - start) if start else b""
        for new_place, kind, old_place in breaks:
            for place, old, new in sorted(((new_place, 0, kind), (old_place, kind, 0))):
                corrections += struct.pack("<HBBB", place, 1, old, new)
        room = next(room for room in rooms if room[1] - room[0] >= len(corrections))
        rom.place(room[0], corrections, room[1])
        rom.replace(entry, rom.read(entry, 16), struct.pack("<4I", first_sum, new_sum, room[0], room[0] + len(corrections)))
        room[0] += len(corrections)


def repair_names(rom):
    """NAMES: the names of Demi, Wren and Raja in member lists, STATUS window and the MACRO pages."""
    hooks = {".j4": (0x08CA3F54, "0234a0e3"), ".j5": (0x08CC4F38, "825389e0"), ".j6": (0x08CBDC20, "104c2de9"),
             ".j7": (0x08CCFFA4, "822381e0"), ".j8": (0x08CCEB74, "1700a0e3"), ".j9": (0x08CCEBF4, "1a00a0e3"),
             ".j10": (0x08CCF260, "0500a0e3")}
    sections = {name: at for name, (at, _) in hooks.items()}
    parts = assemble(os.path.join(HERE, "psiv_names.s"), {**sections, ".newa": ROOM_B})
    for section, (at, old) in hooks.items():
        rom.replace(at, old, parts[section])
    rom.place(ROOM_B, parts[".newa"], ROOM_B_END)

    # Forren and Su Raja start one and two letters later in the table of the native texts
    for pointer, old, new in ((0x092547B0, 0x48, 0x49), (0x092547BC, 0x4E, 0x50)):
        rom.replace(pointer, bytes((old, 0x23, 0x27, 9)), bytes((new, 0x23, 0x27, 9)))


def repair_wren(rom):
    """BUG FIXES: one skill of Wren falls from 18 uses at level 90 to 8 at level 91."""
    hook = rom.by_lane(0x0922D678, 0x0924FC78)
    new_at = 0x0920DF4C
    parts = assemble(os.path.join(HERE, "psiv_wren_level_91.s"), {".j11": hook, ".newb": new_at},
                     {"OPTGET": option_reader(rom)})
    rom.replace(hook, "0110d1e5", parts[".j11"])
    rom.place(new_at, parts[".newb"], ROOM_B_END)


def repair_letters(rom):
    """The letters of the menus stood on an uneven line."""
    # a special case moved letters 8 to 10 of text row 13 up by one dot (OPTIONS, lists of things and buttons)
    rom.replace(0x08CA1C54, "031001e0", "0010a0e3")
    # full stop and comma hung in the middle of the line: seven bytes each in the small letters
    small_letters = 0x08CA991C
    rom.replace(small_letters + 7 * 82, "00000000020000", "00000000000606")
    rom.replace(small_letters + 7 * 84, "00000000020200", "00000000000602")


def repair_tool_pages(rom):
    """The pages of the debug menu: the last line stood on the frame, names began on it, one entry was too long."""
    rom.replace(0x08861C94, "9230a0e3", "9a30a0e3")
    for place in (0x08861D3C, 0x08861D60, 0x08861DB0, 0x08861E1C, 0x08861ECC):
        rom.replace(place, "1400a0e3", "1c00a0e3")
    rom.replace(0x08861D84, "2c00a0e3", "3400a0e3")
    rom.replace(0x0886CF8E, b"WARP TO STORY EVENT", b"WARP TO EVENT".ljust(19, b"\0"))


def repair_sound_blocks(rom):
    """The interrupt that lets the sound go on in the other buffer: psiv_sound_blocks.s.  It is loaded to 03005A00."""
    at = 0x09EF1AB0
    parts = assemble(os.path.join(HERE, "psiv_sound_blocks.s"), {".part": at})
    old = ("8f10a0e3 fe1c81e3 b026d0e1 7f2082e2 032002e0 010052e1 faffff3a 80209fe5 0010a0e3 633ea0e3 "
           "b612c0e1 9e2324e0 b426d0e1 0c2052e0 0120a031 0e1082e2 7f1e01e2 011084e0 101081e2 1c1080e5")
    rom.replace(at, bytes.fromhex(old), parts[".part"])


def repair_dirty_tile_queue(rom):
    """IV-23: expand PSIV field dirty-tile queue from 8 to 64 entries (6 bytes each) at 0x0203AC00.

    On Weapon Plant F3, 28 animated floor map tiles toggle on a single frame. The original
    8-entry queue at 0x02028C2C (48 bytes, immediately followed by another variable at
    0x02028C5C) overflows on tile 9 and sets full_rebuild_flag (0x02028F6D = 1), triggering
    a redundant full 16 KB map rebuild every ~9 frames. Relocating to 0x0203AC00..0x0203ADFF
    (512 bytes, 0 ROM literal refs, safely above FightMemory and below TILES at 0x0203B000)
    and raising the enqueue limit in 0x0882949C from 8 to 64 keeps all 28+ updates queued
    without stalling movement or dropping visible tile changes.
    """
    old_queue = struct.pack("<I", 0x02028C2C)
    new_queue = struct.pack("<I", 0x0203AC00)
    for ptr in (0x088136C8, 0x08829550, 0x088338CC, 0x08CA44AC):
        rom.replace(ptr, old_queue, new_queue)
    rom.replace(0x08829504, "080053e3", "400053e3")  # cmp r3, #8 -> cmp r3, #64


def repair_enemy_move_colours(rom):
    """IV-16: add 55 missing Palette_Line_3 entries verified against public ps4.asm.

    Covers:
    - 4 ArmDrone/FlattrPlnt/Ripper/Piercer entries (drawings 31, 86, 96, 99)
    - 22 variant entries sharing exact EnemyAttack_* routine & skill ID with a listed entry
    - 29 additional cmpi.w + bne fall-through Palette_Line_3 entries (including Lashiec,
      DarkForce1, GyLaguiah, SaLews, DElmLars, ChaosSorcr, TechUser, TwinArms, SandWorm,
      ShadowSabr, DarkMaraud, StoneHeads, FloatMine).
    Relocates the extended 112-entry table (1,121 bytes) from the menu installer's dynamically placed table (no trailing room)
    to 0x09F6E200 (within a 2,940-byte 0xFF run at 0x09F6E1D4 across all four R26 ROMs).
    """
    ptr_addr = 0x08AD8478
    # Menu lengths change as unrelated options and dialogue evolve.
    # Read the pointer written by mend_enemy_move_colours, not the R26 address.
    old_ptr = struct.unpack("<I", rom.read(ptr_addr, 4))[0]
    new_ptr = 0x09F6E200
    from install import CODE_START, CODE_END
    if old_ptr & 3 or not CODE_START <= old_ptr <= CODE_END - 571:
        raise ValueError("legacy palette pointer outside menu region")
    old_data = rom.read(old_ptr, 571)
    if zlib.crc32(old_data) != 0x07F5290E or old_data[-1] != 0xFF or len(set(old_data[:-1:10])) != 57:
        raise ValueError("unexpected legacy palette table")
    levels = (0, 4, 9, 13, 18, 22, 27, 31)
    extra = (
        (31, (0x6CE, 0x04C, 0x48E, 0xEEE)),
        (86, (0xCAC, 0xA6A, 0x848, 0xEEE)),
        (96, (0x6CE, 0x28E, 0x02C, 0xEEE)),
        (99, (0xCAC, 0xA6A, 0x848, 0xEEE)),
        (50, (0x6CE, 0x28E, 0x24C, 0xEEE)),
        (57, (0xEC6, 0xEA0, 0xE60, 0xEEE)),
        (104, (0xCAC, 0xA6A, 0x848, 0xEEE)),
        (105, (0xCAC, 0xA6A, 0x848, 0xEEE)),
        (111, (0xEEE, 0xEC6, 0xE80, 0xEEE)),
        (115, (0xEE8, 0xCA4, 0x860, 0xEEE)),
        (121, (0xEE6, 0xEA2, 0xC60, 0xC22)),
        (122, (0x6CE, 0x28E, 0x24C, 0x008)),
        (133, (0xCE8, 0x8A4, 0xEEE, 0xEEE)),
        (134, (0x246, 0x468, 0xEEE, 0x024)),
        (143, (0x246, 0x468, 0x68A, 0x024)),
        (145, (0xAAA, 0x888, 0x666, 0x444)),
        (148, (0x6CE, 0x28E, 0x24C, 0x008)),
        (149, (0x246, 0x468, 0x68A, 0x024)),
        (150, (0xA20, 0xE60, 0xEA0, 0x200)),
        (151, (0xAAA, 0x888, 0x666, 0x444)),
        (152, (0xAAA, 0x666, 0x444, 0x222)),
        (155, (0x6CE, 0x28E, 0x24C, 0x008)),
        (182, (0xEE6, 0xEA2, 0xC60, 0xC22)),
        (183, (0xCCC, 0xAAA, 0x888, 0x666)),
        (185, (0xCCC, 0xAAA, 0x888, 0x666)),
        (188, (0xCCC, 0xAAA, 0x888, 0x666)),
        (33, (0x6CE, 0x28E, 0x24C, 0x008)),
        (34, (0x6CE, 0x28E, None, None)),
        (37, (0x8EA, 0x4A6, 0x082, 0x060)),
        (46, (0x6CE, 0x28E, 0x24C, 0x008)),
        (55, (0x6CE, 0x28E, 0x02C, None)),
        (60, (0x6CE, 0x2AE, 0x06E, None)),
        (61, (0xAE8, 0x8C4, 0x6A2, 0x482)),
        (62, (0x6CE, 0x2AE, 0x06E, None)),
        (63, (0xAE0, 0x6A0, 0x480, None)),
        (64, (0xEE0, 0xEA0, 0xC80, 0xA60)),
        (65, (0x6CE, 0x2AE, 0x06E, None)),
        (66, (0xEE0, 0xEA0, 0xC80, 0xA60)),
        (72, (0xEEA, 0xEC8, 0xEA6, 0xC00)),
        (74, (0xEEA, 0xEC8, 0xEA6, 0xC00)),
        (78, (0xEEA, 0xEC8, 0xEA6, 0xC00)),
        (93, (0xACC, 0x8AA, 0x688, 0x466)),
        (103, (0xEE8, 0xEA0, 0xE60, 0xC00)),
        (119, (0xE8C, 0xC6A, 0xA48, 0x826)),
        (128, (0xEE8, 0xEA0, 0xE60, 0xC40)),
        (154, (0xEC6, 0xE80, 0xE60, 0xC00)),
        (172, (0x6CE, 0x06E, 0x02C, None)),
        (173, (0xAE8, 0x6C4, None, None)),
        (178, (0xEC6, 0xE80, 0xE60, 0xC00)),
        (189, (0x6CE, 0x28E, 0x24C, 0x008)),
        (192, (0xAE6, 0x6A0, 0x480, 0xAE6)),
        (193, (0xAE6, 0x6A0, 0x260, 0x240)),
        (195, (0x6CE, 0x2AE, 0x06E, None)),
        (196, (0x6CE, 0x28E, 0x24C, None)),
        (197, (0xEE6, 0xEA0, 0xE60, None)),
    )
    table = bytearray(old_data[:-1])
    listed = {old_data[i] for i in range(0, len(old_data) - 1, 10)}
    for drawing, cols in extra:
        if drawing in listed:
            raise AssertionError(f"drawing {drawing} already present")
        listed.add(drawing)
        mask = sum(1 << k for k, c in enumerate(cols) if c is not None)
        gba = [0 if c is None else levels[c >> 1 & 7] | levels[c >> 5 & 7] << 5 | levels[c >> 9 & 7] << 10 for c in cols]
        table += struct.pack("<BB4H", drawing, mask | 0x80, *gba)
    table.append(0xFF)
    if len(table) != 1121 or len(listed) != 112 or 30 in listed:
        raise ValueError("invalid extended palette list")
    rom.replace(new_ptr, bytes([0xFF]) * len(table), bytes(table))
    rom.replace(ptr_addr, struct.pack("<I", old_ptr), struct.pack("<I", new_ptr))
