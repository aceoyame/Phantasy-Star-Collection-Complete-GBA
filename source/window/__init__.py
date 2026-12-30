"""window - Phantasy Star IV in the GBA's window: as much of the original picture as fits.

The original draws 320x224 dots, the GBA shows 240x160.  Earlier builds solved that in two ways that both lose something: the
fields showed the upper left part of the original picture, and the story pictures were scaled down.  Stage26 is the ROM in
which this is done better.  Until R13 it had a shifted camera and 40 story pictures at full size; this module completes it:

    camera          the leader stands in the middle of our window, as he does in the original's
    story pictures  all 310 at the size of the original, page by page arranged for our window (story_pictures.c, story_places.h)
                    and, as in the original, above the map instead of a black screen (story_background.c)
    text window     stands at the lower edge; the space below it was empty
    map picture     is put together in two frames instead of 29 when a window opens (map_picture.c)
    faces           of the speakers at the size of the original (faces.c)
    shops, inns     have the keeper's face, shops his greeting and what each thing is, as in the original (shop.c)
    pages           appear without garbage and torn edges (show_page.c)
    map tiles       are put back after a fight that has written over them (map_tiles.c); both lanes need it

What was measured and how the pictures were arranged: docs/parts/PS4_WINDOW.md.
"""
import os
import re
import subprocess
import tempfile

from rompatch import arm_branch, arm_jump, thumb_call, words
from window import battle, fields, igglanova, mixed

HERE = os.path.dirname(os.path.abspath(__file__))
FLAGS = ("-mcpu=arm7tdmi -mthumb -Os -ffreestanding -fno-builtin -fno-common -fno-jump-tables -nostdlib "
         "-Wall -Wextra -Werror").split()

# What nothing reads any more, because we draw it from the original's data:
STORY_PICTURES = ((0x091A10CC, 0x09202A34), (0x092701F8, 0x09271438))         # the small ones, and their colours
FULL_SIZE_PICTURES = ((0x0922B000, 0x0924CE40),)      # Stage26 had the first 40 at full size
# Small battlefields, packed.  They stand from 08BA815C to 08BF82C8.
BATTLEFIELDS = ((0x08BACCFC, 0x08BC969A), (0x08BCC520, 0x08BF5FDC))
NATIVE8_IN_STAGE26 = 0x08BE0000                          # from here on that room belongs to native8/ (ROOMS)
NATIVE8_IN_MAINLINE = 0x091A3400                         # the same, in STORY_PICTURES[0]
# The last KiB of the room of the in-game code (ingame/install.py), in the old cartridge image where nothing reads it.
SHOP_ROOM = (0x08B8F960, 0x08B9015B)

STORY_SOURCES = ("story_pictures.c", "unpack.c", "map_tiles.c", "map_picture.c", "map_picture.s", "story_background.c", "show_page.c", "faces.c")
SMALL_BATTLE_SOURCES = ("critical.c", "critical.s")      # for the fights that the GBA version draws
BATTLE_SOURCES = ("battle.c", "battle_background.c", "battle_end.c", "battle_enemies.c", "battle_last.c", "battle_party.c", "battle_redraw.c", "battle_status.c",
                  "battle_zio.c", "battle_destruct.c", "battle_salvos.c", "battle_spans.c", "battle.s")


def apply(rom):
    """Both versions show the story pictures at full size.  Stage26 also gets the new camera and the battles at full size.
    rom.battles: None, or a battle_choice.Choice that is not what this lane always was."""
    rom.free_rooms = []                                   # what nothing else needs, (start, end): install.place_far_texts()
    if getattr(rom, "battles", None):
        address = choose_battles(rom)
    elif rom.lane == "STAGE26":
        move_camera(rom)
        # Of the two parts of BATTLEFIELDS only the second is overwritten; the game's own routines see nothing of it any more.
        make_empty(rom, STORY_PICTURES + FULL_SIZE_PICTURES + BATTLEFIELDS[1:])
        address = put_code(rom, STORY_SOURCES + BATTLE_SOURCES, BATTLEFIELDS[1], ("-DFULL_SIZE_BATTLES",))
        connect_full_size_battles(rom, address)
    else:
        make_empty(rom, STORY_PICTURES)
        address = put_code(rom, STORY_SOURCES + SMALL_BATTLE_SOURCES, STORY_PICTURES[0])
        rom.free_rooms = [fields.replace(rom, set())]     # the battlefields stay as they are, but need less room
    # every fight goes through our routines: map_tiles.c, battle.c
    rom.replace(0x088F832C, words(0x08C80300, 0x08C7D568), words(address["random_fight"] | 1, address["event_fight"] | 1))
    if "hit_with_flash_entry" in address:                  # critical.c
        for at in (0x08C7F6B4, 0x08C7F800):
            rom.replace(at, arm_branch(at, 0x08844854, link=True), arm_branch(at, address["hit_with_flash_entry"], link=True))
        rom.replace(0x0883BC08, words(0x08844854), words(address["hit_with_flash_entry"]))
    # the battlefield comes out of the white, and then nothing is brighter any more: no matter what was set before (map_tiles.c)
    rom.replace(0x08C800F0, words(0xE1D450B0, 0xE1D460B4), words(0xE3A05000, 0xE3A06000))
    # the picture of the map behind a window: map_picture.c
    rom.replace(0x08852260, words(0xE2090001, 0xE2092007), arm_jump(address["map_picture_entry"]))
    rom.replace(0x08C9CDA0, words(0xE92D4FF0, 0xE28DB01C), arm_jump(address["draw_people_entry"]))
    # a finished page comes to the screen: show_page.c.  It hides the sprites itself, 08852648 did that too early.
    rom.replace(0x088280AC, arm_branch(0x088280AC, 0x08C9704C), arm_branch(0x088280AC, address["show_page_entry"]))
    rom.replace(0x0904FE40, words(0xE92D4800, 0xE1A0B00D), arm_jump(address["show_story_page_entry"]))
    rom.replace(0x08852648, words(0xE3A00000), arm_branch(0x08852648, 0x08852678))
    # The routine that takes the layers of the map away moved layer 2 to its beginning in the middle of a picture: STR R4,[R5,#28] and #32
    for at in (0x09050198, 0x090501C0):
        rom.replace(at, words(0xE585401C, 0xE5854020), words(0xE1A00000, 0xE1A00000))
    draw_story_pictures(rom, address)
    lower_text_window(rom)
    # the list of START is a cell too short, MACRO stood on its frame: MOV R3,#14 -> MOV R3,#15 (window heights, cells of 6 dots)
    rom.replace(0x08CCB084, words(0xE3A0300E), words(0xE3A0300F))
    # IV-09: the SAVE window is a row too short, SYS stood on its bottom frame: CMP R3,#0x600 -> CMP R3,#0x680
    for at in (0x08CA2D90, 0x08CA2DA0):
        rom.replace(at, words(0xE3530C06), words(0xE3530D1A))
    enlarge_faces(rom, address)
    furnish_shop(rom, address)


def connect_full_size_battles(rom, address):
    battle.apply(rom, address)
    # pictures for the small screen that some moves paste: King Rappy's Earthquake, Zio's two (battle.c)
    for at, routine in ((0x088F7614, "hide_standing_enemy"), (0x088F75E8, "paste_nothing"), (0x088F7642, "paste_nothing")):
        rom.replace(at, thumb_call(at, 0x088F79A6), thumb_call(at, address[routine]))
    # where a combination attack stands: battle.s
    rom.replace(0x087FA3DE, thumb_call(0x087FA3DE, 0x087FB47C), thumb_call(0x087FA3DE, address["combination_places"]))
    # the game's check of each combination attack, at 087F8574: battle_destruct.c draws Destruct's flashes around it
    rom.replace(0x087F8574, thumb_call(0x087F8574, 0x0866AAF8), thumb_call(0x087F8574, address["check_combination"]))
    rom.replace(0x87fa458, thumb_call(0x87fa458, 0x87fb6d4), thumb_call(0x87fa458, address["combination_frame"]))
    rom.replace(0x87fa468, thumb_call(0x87fa468, 0x87fb550), thumb_call(0x87fa468, address["load_combination_frame"]))
    rom.replace(0x87fa4bc, thumb_call(0x87fa4bc, 0x87fb7dc), thumb_call(0x87fa4bc, address["finish_combination_sprites"]))
    rom.replace(0x0883E766, thumb_call(0x0883E766,0x088355E4), thumb_call(0x0883E766,address["combination_spans"]))
    # DESTRUCT minimum duration at 0888E170 + 13*4 = 0888E1A4: 31 -> 184 frames so the 7-step brighten-in + 16 flashes + 7-step fade-out complete
    rom.replace(0x0888E1A4, words(31), words(184))
    # BLIZZARD (step 5) & FIRESTORM (step 4) shared duration array at 0944653C + 0x882C = 0944ED68:
    # last two frames were 127 and 88 (215 frames of frozen cylinder); trim to 10 and 8 to match original pacing
    rom.replace(0x0944ED6F, bytes([127, 88]), bytes([10, 8]))
    # IV-02: battle ally target cursor starts on leftmost ally (matches Battle_AllyCursorPosIndex; covers all 3 callers)
    rom.replace(0x08832B04, words(0xE59FC000, 0xE12FFF1C, 0x08CB0774), words(0xE59FC000, 0xE12FFF1C, address["ally_cursor_start_entry"]))
    # the game unpacks a whole battlefield for some effects (GRA); ours overwrite the packed ones: battle.s
    for at in (0x08C7D90C, 0x08C7D930, 0x08C7D968):
        rom.replace(at, arm_branch(at, 0x095F9AD0, link=True), arm_branch(at, address["packed_picture_entry"], link=True))


# These battlefields the game also unpacks by itself, outside of fights.
ALSO_ELSEWHERE = {0, 1, 16, 31}


def choose_battles(rom):
    """Battles that are neither those of Mainline nor those of Stage26: battle_choice.py"""
    choice = rom.battles
    if choice.lane() != rom.lane:
        raise ValueError(f"{choice.label()} is built on {choice.lane()}")
    return stage26_battles(rom, choice) if rom.lane == "STAGE26" else mainline_battles(rom, choice)


def stage26_battles(rom, choice):
    """All fighters at full size, but some battlefields may stay as they are in Mainline."""
    move_camera(rom)
    make_empty(rom, STORY_PICTURES + FULL_SIZE_PICTURES)
    small = set(range(fields.COUNT)) - choice.full_size_fields()
    room = fields.replace(rom, set(), small | ALSO_ELSEWHERE)
    room = (room[0], min(room[1], NATIVE8_IN_STAGE26))
    settings, room = small_fields(rom, small, room)
    address = put_code(rom, STORY_SOURCES + BATTLE_SOURCES + igglanova.SOURCES, room, ("-DFULL_SIZE_BATTLES", *settings, *igglanova.SETTINGS))
    connect_full_size_battles(rom, address)
    igglanova.apply(rom, address)
    return address


def small_fields(rom, small, room):
    """battle_background.c, SMALL_FIELDS.  Returns the flags and what is left of the room."""
    if not small:
        return (), room
    numbers = b"".join(bytes(fields.shared_numbers(rom, number)) for number in range(fields.COUNT))
    rom.place(room[0], numbers, room[1])
    bits = sum(1 << number for number in small)
    return (f"-DSMALL_FIELDS={bits:#x}u", f"-DSMALL_FIELD_COLOURS_AT={room[0]:#x}"), (room[0] + len(numbers), room[1])


def mainline_battles(rom, choice):
    """Ordinary fights are those of Mainline.  The battlefields, and how bosses look, may be those of Stage26: mixed.py"""
    import battle_choice
    chosen = battle_choice.bosses(rom) if choice.bosses == battle_choice.STAGE26 else frozenset()
    make_empty(rom, STORY_PICTURES)
    room = fields.replace(rom, choice.full_size_fields())
    if not chosen:
        rom.free_rooms = [room]
        return put_code(rom, STORY_SOURCES + SMALL_BATTLE_SOURCES, STORY_PICTURES[0])
    settings, room = small_fields(rom, set(range(fields.COUNT)) - choice.full_size_fields(), room)
    groups = battle_choice.helpers(rom, chosen)
    small = mixed.small_art(rom, {kind for group in groups for kind in group} - chosen, room[0])
    rom.place(room[0], small, room[1])
    address = put_code(rom, STORY_SOURCES + SMALL_BATTLE_SOURCES + mixed.SOURCES + igglanova.SOURCES, (room[0] + len(small), room[1]),
                       (*mixed.flags(chosen, room[0]), *settings, *igglanova.SETTINGS))
    rom.free_rooms = [rom.room_behind_code, (STORY_PICTURES[0][0], NATIVE8_IN_MAINLINE)]
    mixed.apply(rom, chosen, groups, address)
    igglanova.apply(rom, address)
    return address


def make_empty(rom, places):
    for start, end in places:
        rom.replace(start, rom.read(start, end - start), bytes(end - start))


# ---- camera ----
# The original keeps the leader at (152, 88), which is the middle of 320x224.  Our middle is (112, 68): the figure is 16 dots
# wide and stands on the lower half of its 32 lines, and the text window covers the lowest lines.

ORIGINAL_CAMERA, OUR_CAMERA = (152, 88), (112, 68)

# Each pair of places computes "camera = leader - constant, but not below 0" for x and for y: CMP, MOV and SUB with the constant.
CAMERA_COPIES = (
    (0x0880871C, 0x0880874C), (0x08809624, 0x08809654), (0x0880984C, 0x0880987C), (0x088207C8, 0x088207F4),
    (0x088208D4, 0x08820900), (0x08821384, 0x088213C0), (0x08822CF0, 0x08822D1C), (0x0882E184, 0x0882E1B0),
    (0x0882E3AC, 0x0882E3D8), (0x0882F26C, 0x0882F298), (0x09EED2E4, 0x09EED314), (0x09EED44C, 0x09EED47C),
    (0x09EED5EC, 0x09EED61C), (0x09EEDE08, 0x09EEDE34),
)
# Scenes that move the camera to a place add (400h - constant) and cut the sum to ten bits.
CAMERA_MOVES = ((0x08824728, 0x08824730), (0x08851F4C, 0x08851F44), (0x088534F4, 0x0885350C), (0x08854574, 0x08854570))
SCENE_WALKS = (((0x088330B8, 0x2C00), (0x088330BC, 0x2400), (0x088330BE, 0x3C00)),
               ((0x088330D8, 0x2A00), (0x088330DC, 0x2200), (0x088330DE, 0x3A00)))


def arm_constant(value):
    """A number as the operand of an ARM instruction: 8 bits, turned right by an even number of places."""
    for turn in range(16):
        rest = (value << 2 * turn | value >> 32 - 2 * turn) & 0xFFFFFFFF if turn else value
        if rest < 256:
            return turn << 8 | rest
    raise ValueError(f"{value:X} cannot be written into an instruction")


def change_constant(rom, at, old, new, kinds):
    """Changes the constant of the instruction at this address if it is one of these kinds.  Returns True if it did."""
    instruction = int.from_bytes(rom.read(at, 4), "little")
    if instruction & 0xFFF != arm_constant(old) or instruction & 0x0FF00000 not in kinds:
        return False
    rom.replace(at, words(instruction), words(instruction & ~0xFFF | arm_constant(new)))
    return True


def move_camera(rom):
    add, sub, cmp, mov = 0x02800000, 0x02400000, 0x03500000, 0x03A00000
    for axis in (0, 1):
        old, new = ORIGINAL_CAMERA[axis], OUR_CAMERA[axis]
        for copy in CAMERA_COPIES:
            around = range(copy[axis] - 96, copy[axis] + 32, 4)
            if sum(change_constant(rom, at, old, new, (sub, cmp, mov)) for at in around) != 3:
                raise ValueError(f"{copy[axis]:08X}: the camera's constant is not there three times")
        for move in CAMERA_MOVES:
            if not change_constant(rom, move[axis], 0x400 - old, 0x400 - new, (add,)):
                raise ValueError(f"{move[axis]:08X}: no camera movement here")
    # The same once more in Thumb code, while a scene lets people walk (088330B0): CMP, MOV and SUB for x and for y.
    for axis, copy in enumerate(SCENE_WALKS):
        for at, instruction in copy:
            rom.replace(at, (instruction | ORIGINAL_CAMERA[axis]).to_bytes(2, "little"), (instruction | OUR_CAMERA[axis]).to_bytes(2, "little"))
    # Stage26 moved the finished picture by (16, 8), without telling the edges of the maps.  Not needed any more.
    rom.replace(0x08C4D198, arm_branch(0x08C4D198, 0x0924D8D0), words(0xE92D0030))
    rom.replace(0x08C7D4F4, arm_branch(0x08C7D4F4, 0x0924D8C0, link=True), arm_branch(0x08C7D4F4, 0x08C4D13C, link=True))


# ---- story pictures ----

def put_code(rom, sources, room, settings=()):
    """Compiles C and assembler files and puts them at the beginning of a room.  Returns {name: address} of what is in them."""
    start, end = (room[0] + 31) & ~31, room[1]
    with tempfile.TemporaryDirectory() as folder:
        program, binary = os.path.join(folder, "window.elf"), os.path.join(folder, "window.bin")
        command = ["arm-none-eabi-gcc", *FLAGS, *settings, "-Wl,-T," + os.path.join(HERE, "link.ld"), f"-Wl,--defsym=CODE_START={start:#x}", "-o", program,
                   *(os.path.join(HERE, name) for name in sources), "-lgcc"]
        result = subprocess.run(command, capture_output=True, text=True, check=False)
        if result.returncode or "warning" in result.stderr:
            raise RuntimeError(result.stderr)
        subprocess.run(["arm-none-eabi-objcopy", "-O", "binary", "-j", ".text", program, binary], check=True)
        listing = subprocess.run(["arm-none-eabi-nm", program], capture_output=True, text=True, check=True).stdout
        with open(binary, "rb") as code:
            finished = code.read()
        rom.place(start, finished, end)
        rom.room_behind_code = start + len(finished), end
    return {name: int(address, 16) for address, _, name in (line.split() for line in listing.splitlines() if line.split()[0] != "U")}


def check_places():
    """Story pictures: four dots are drawn at a time, and nothing may stick out below.  Battlefields: 140 lines each."""
    with open(os.path.join(HERE, "story_places.h"), encoding="utf-8") as header:
        places = re.findall(r"\[(\d+)\] = \{(-?\d+), (\d+), 1\}", header.read())
    wrong = [number for number, x, y in places if int(x) % 4 or int(y) > 160]
    if len(places) != 310 or wrong:
        raise ValueError(f"story_places.h: {len(places)} pictures, wrong places: {wrong}")
    with open(os.path.join(HERE, "battlefields.h"), encoding="utf-8") as header:
        for number, ranges in re.findall(r"\[(\d+)\] += \{(.*)\},", header.read()):
            lines = [line for first, last in re.findall(r"\{(\d+), (\d+)\}", ranges) for line in range(int(first), int(last) + 1)]
            if len(lines) != 140 or lines != sorted(set(lines)) or lines[-1] > 191:
                raise ValueError(f"battlefields.h: battlefield {number} has {len(lines)} lines")


def draw_story_pictures(rom, address):
    check_places()
    # the map behind them; and black instead of white while a black page is made: story_background.c
    rom.replace(0x0882522C, arm_branch(0x0882522C, 0x08AD83F0), arm_branch(0x0882522C, address["story_page_entry"]))
    rom.replace(0x088252C8, words(0xE3A01080), words(0xE3A01000))
    # the game's routine for one picture, r0 = its number: LDR R12,[PC] / BX R12 / address (Thumb)
    rom.replace(0x0882538C, words(0xE92D4FF0, 0xE28DB01C, 0xE24DD02C), words(0xE59FC000, 0xE12FFF1C, address["ps4_draw_story_picture"] | 1))


# ---- text window ----

def lower_text_window(rom):
    """The window and the small YES/NO window move down by 12 lines."""
    for at, old, new in (
        (0x08826C50, 0xE3A03070, 0xE3A0307C),         # window: line 112 -> 124
        (0x08826C94, 0xE3A03090, 0xE3A0309C),         # its last lines: 144 -> 156
        (0x08826DB4, 0xE3A01050, 0xE3A0105C),         # YES/NO: line 80 -> 92
    ):
        rom.replace(at, words(old), words(new))


def enlarge_faces(rom, address):
    """The face of the speaker has 48 x 48 dots instead of 40 x 40: faces.c."""
    rom.replace(0x0882637C, words(0xE92D4C10, 0xE28DB008), arm_jump(address["load_face_entry"]))
    # what is copied to the tiles of the sprites: 256 words for the face, and always the rest, 256 for YES/NO and 32 for the face
    rom.replace(0x08826B5C, words(0xE3A010C8), words(0xE3A01C01))
    rom.replace(0x08826B9C, words(0x1A000008), words(0xE1A00000))
    rom.replace(0x08826BB0, words(0xE2810038), words(0xE2810020))
    rom.replace(0x08826CE8, words(0xE3A0004A, 0xE28E1C23), arm_jump(address["face_sprites_entry"]))


def furnish_shop(rom, address):
    """The keeper's face, in shops his greeting and the descriptions of the goods: shop.c."""
    make_empty(rom, (SHOP_ROOM,))
    shop = put_code(rom, ("shop.c", "shop.s"), SHOP_ROOM, (f"-DGET_TILES_AT={address['get_tiles'] | 1:#x}",))
    rom.replace(0x08C80358, words(0xE8BD8030), arm_branch(0x08C80358, shop["fight_return_entry"]))
    for at, old, new in ((0x08C99EFC, 0x088280AC, "shop_picture_entry"),           # the shop's picture is ready
                         (0x08C9ACAC, 0x08C99F2C, "shop_first_choice_entry")):    # BUY or SELL, just after coming in
        rom.replace(at, arm_branch(at, old, link=True), arm_branch(at, shop[new], link=True))
    for at in (0x08C987C0, 0x08C98954, 0x08C989FC, 0x08C98A88, 0x08C98AC4, 0x08C98C68, 0x08C98D28):      # the inn begins a new picture
        rom.replace(at, arm_branch(at, 0x088532FC, link=True), arm_branch(at, shop["inn_picture_entry"], link=True))
    # IV-03: EQUIP stat comparison arrow was missing H-flip bit 11 (0x0800), pointing left instead of right
    rom.replace(0x08CBBFA8, words(0xE59D2024), arm_branch(0x08CBBFA8, shop["equip_arrow_entry"]))
    rom.replace(shop["equip_arrow_entry"] + 8, words(0xE1A00000), arm_branch(shop["equip_arrow_entry"] + 8, 0x08CBBFAC))
