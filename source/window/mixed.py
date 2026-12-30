"""mixed - fights of the GBA version, with some enemies as in Stage26 (battle_choice.py says which).

Stage26 replaces the whole battle picture.  Here both ways to draw a fight stay in the ROM, and every fight takes one of them: with one of
the chosen enemies in it, it is drawn by our routines (battle*.c with MIXED_BATTLES), otherwise by the game's own ones, exactly as in
Mainline.  battle_mixed.s has the ways in, battle.c decides (choose_renderer), battle.h explains.

    battlefields   fields.py packs them again.  Our routines unpack those of the original themselves
    code           stands behind the packed battlefields
    enemies        the chosen ones get back the tiles of the original (battle.py); the others keep those of the GBA version
    helpers        an enemy that is not chosen but fights beside a chosen one, and is drawn by our routines: small tiles of his own
"""
import struct

from rompatch import arm_branch, thumb_call, words
from window import battle, fields

# battle_destruct.c, battle_salvos.c and battle_spans.c are not here: moves look as in the GBA version
SOURCES = ("battle.c", "battle_background.c", "battle_end.c", "battle_enemies.c", "battle_last.c", "battle_party.c", "battle_redraw.c",
           "battle_status.c", "battle_zio.c", "battle.s", "battle_mixed.s")
NO_MORE = 0xFFFFFFFF
KNOWN_WIDTH = 6                                         # dots of a small cell

def flags(chosen, small_art):
    bits = [sum(1 << kind % 32 for kind in chosen if kind // 32 == word) for word in range(5)]
    return ("-DFULL_SIZE_BATTLES", "-DMIXED_BATTLES", "-DOUR_KINDS=" + ",".join(f"{word:#x}" for word in bits), f"-DSMALL_ART_AT={small_art:#x}")


def art_of(rom, kind):
    return struct.unpack("<8I", rom.read(battle.ENEMY_ART + 32 * kind, 32))


def check_helpers(rom, groups, chosen):
    """Helpers must not touch those whom they help: their cells have another size, and each is drawn alone.  Places as corner_of() has them."""
    for at in (*_event_places(rom),):
        kinds = tuple(kind for kind, _ in at)
        if kinds not in groups:
            continue
        spans = []
        for kind, place in at:
            size = 8 if kind in chosen else KNOWN_WIDTH
            width = art_of(rom, kind)[6] * size
            left = (place & 0x7F) * 6 - width // 2
            spans.append((left, left + width, kind))
        for (_, right, a), (left, _, b) in zip(sorted(spans), sorted(spans)[1:]):
            if right > left:
                raise ValueError(f"enemies {a} and {b} would overlap by {right - left} dots")


def _event_places(rom):
    import battle_choice
    for source in (battle_choice.EVENT_GROUPS, *battle_choice.RANDOM_GROUPS):
        data, at = fields.kosinski(fields.original(rom, source, 0x1200), 0), 0
        while (end := data.find(0xFF, at)) >= 0:
            group = data[at:end]
            if len(group) > battle_choice.FIRST_KIND:
                count = group[battle_choice.KIND_COUNT]
                yield list(zip(group[battle_choice.FIRST_KIND::2][:count], group[battle_choice.FIRST_KIND + 1::2][:count]))
            at = end + 1


def small_art(rom, kinds, start):
    """The table SMALL_ART of battle_enemies.c and the tiles behind it, for the address `start`."""
    image = rom.read(battle.IMAGE_END - 0x2FFFFF, 0x300000)[::-1]
    table, tiles_at, body = [], start + 12 * (len(kinds) + 1), b""
    for kind in sorted(kinds):
        art, places = art_of(rom, kind), []
        for entry, size in ((6, art[1]), (10, art[3])):
            source = int.from_bytes(image[battle.TILE_LISTS + 20 * kind + entry:][:4], "big")
            tiles = battle.nemesis(image, source) if size else b""
            if len(tiles) != size:
                raise ValueError(f"enemy {kind}: {len(tiles) // 32} tiles instead of {size // 32}")
            places.append(tiles_at + len(body))
            body += battle.small_versions(rom, kind, tiles, art, entry == 6, image)
        table += [kind, *places]
    return words(*table, NO_MORE, 0, 0) + body


def apply(rom, chosen, groups, address):
    """The ways from the game's code to ours.  address: {name: address} of battle.s and battle_mixed.s"""
    jump = battle.arm_jump

    def thumb_to_arm(name):
        return bytes.fromhex("004b1847") + words(address[name])       # LDR R3,[PC] / BX R3

    # numbers that hold the address of a routine
    rom.replace(0x0883D068, words(0x08AD82B4), words(address["background_copy_entry"]))
    rom.replace(0x088306B8, words(0x088284FC), words(address["battle_colours_entry"]))
    rom.replace(0x0880405C, words(0x08CB71C8), words(address["mixed_enemy_area"]))
    # the first instructions of a routine
    rom.replace(0x087F2C3C, words(0xE3510086, 0x13510087), jump(address["mixed_draw_enemy"]))
    rom.replace(0x088057D8, words(0xE3560001, 0xBA000006), jump(address["mixed_enemy_columns"]))
    rom.replace(0x08844854, words(0xE92D4FF0, 0xE28DB01C), jump(address["mixed_hit_tick"]))
    rom.replace(0x08835400, bytes.fromhex("80b500af98290bd8"), thumb_to_arm("mixed_enemy_colours"))
    rom.replace(0x0884C334, bytes.fromhex("f0b503af95b00b90"), thumb_to_arm("mixed_redraw_enemies"))
    rom.replace(0x08C491FC, bytes.fromhex("f0b503af95b00b90"), thumb_to_arm("mixed_redraw_party"))
    rom.replace(0x0883D09C, bytes.fromhex("f0b503af8bb00d00"), thumb_to_arm("mixed_party_member"))
    rom.replace(0x0883D304, bytes.fromhex("f0b503af93b00e90"), thumb_to_arm("mixed_status_window"))
    rom.replace(0x088F8248, words(0xE59F30E4, 0xE5930000), jump(address["picture_entry"]))
    rom.replace(0x088F6D00, words(0xE92D4DF0, 0xE28DB018), jump(address["fade_entry"]))
    # places inside of one
    rom.replace(0x08839B84, words(0xEB11D778, 0xE1A00000), jump(address["mixed_death"]))
    rom.replace(0x088F82B8, words(0xE59F4088, 0xE59F5088), jump(address["mixed_glow"]))
    rom.replace(0x0883CDC2, thumb_call(0x0883CDC2, 0x0883D03C), thumb_call(0x0883CDC2, address["battlefield_with_colours"]))
    for at, old, new in ((0x0883884C, 0x08CBA850, "mixed_stored_enemy"), (0x08838850, 0x08CBA8A8, "mixed_store_enemy"),
                         (0x08839E40, 0x08C80A00, "mixed_next_step")):
        rom.replace(at, arm_branch(at, old, link=True), arm_branch(at, address[new], link=True))
    for at in (0x08C7D90C, 0x08C7D930, 0x08C7D968):     # the game unpacks a whole battlefield
        rom.replace(at, arm_branch(at, 0x095F9AD0, link=True), arm_branch(at, address["packed_picture_entry"], link=True))

    # Dark Force, the Profound Darkness and Zio.  How they change their form and what is painted over them
    wide = set(battle.WIDE) & chosen
    if wide and wide != set(battle.WIDE):
        raise ValueError("the wide enemies belong together: one of them becomes the next")
    if wide:
        rom.replace(0x0884CC6C, words(0x08045C24), words(address["mixed_change_form"]))
        rom.replace(0x08830E04, words(0x08045C00), words(address["mixed_take_shape"]))
        rom.replace(0x08830298, words(0x3A00005C), words(0xEA00005C))         # the game's own last battle never begins
        rom.replace(0x08804384, words(0x3A000008), words(0xEA000008))
        rom.replace(0x0888E33C, words(0xE92D4FF0), words(0xE12FFF1E))
        for at in (0x088F75E8, 0x088F7642):             # pictures for the smaller Zio
            rom.replace(at, thumb_call(at, 0x088F79A6), thumb_call(at, address["paste_nothing"]))
    if KING_RAPPY in chosen:                            # his Earthquake: battle.c
        rom.replace(0x088F7614, thumb_call(0x088F7614, 0x088F79A6), thumb_call(0x088F7614, address["hide_standing_enemy"]))
    check_helpers(rom, groups, chosen)
    battle.restore_tiles(rom, chosen)
    battle.enlarge_enemies(rom, chosen)


KING_RAPPY = 149
