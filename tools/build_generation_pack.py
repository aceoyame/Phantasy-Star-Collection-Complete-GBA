#!/usr/bin/env python3
"""Optional developer tool to re-extract the dialogue from the original discs. Standard builds use the included tables.

    python3 tools/build_generation_pack.py DISC1 DISC2 [OUT]

DISC1  Phantasy Star Generation:1 (SLPM-62362), English 3.0.3:  the .bin, or its file EVENT.DAT
DISC2  Phantasy Star Generation:2 (SLPM-62553), English 4.00:   the .bin with the translation applied, or its file EVENT.DAT
OUT    folder for the pack, private_generation if nothing is said

This file has no dialogue: only the places of records on the discs, and when they are told.  Only the mapped records are written to OUT.  Records are taken over word for word; the only choice is which turns belong to a scene ("[2:5]").
"""
import hashlib
import json
import os
import re
import struct
import sys

from generation_people import PEOPLE

HERE = os.path.dirname(os.path.abspath(__file__))
EVENT_SHA256 = {1: "ec239a3c64e9e2920931eb26067c555942621769fb79cfe15d14a2522e51f6bd",
                2: "29f9f5e9c0f5d1b5b195c8d7209f2bd75717471d12229235af9fdb42639df7f0"}
EDITION = {1: "Generation 1 English 3.03", 2: "Generation 2 English 4.00"}
PORTRAITS = {"Eusis": 0, "Nei": 1, "Rudger": 2, "Anne": 3, "Huey": 4, "Amia": 5, "Keinz": 6, "Silka": 7,
             "Governor-general": 23, "Governor-general O'Connor": 23}

# slot: (when, records).  A record is "member-place", with the turns that are used behind it if not all are.  "Name:" in front of a
# record that begins without a name on the disc says who it is.  How the conditions are written: source/ingame/generations_ps*.txt.
SCENES = {1: {
    # scenes
    "MYAU JOINS": ("auto stage=1 with=M", ["E052-00071A"]),
    "TYLON JOINS": ("auto stage=2 with=M,T", ["E052-000797"]),
    "NIGHTMARE": ("auto stage=3 has=37 with=M,T", ["E052-000E4E"]),
    "LUTZ JOINS": ("auto stage=4 with=M,T,L", ["E052-00122B"]),
    "HAPSBY": ("auto stage=6", ["E052-00271E"]),
    "THE SCENT": ("auto flag=18 with=M,T", ["E052-0020B0"]),
    "THE DRAGON": ("auto has=3A with=M,T,L", ["E052-002844"]),
    "THE SHIELD": ("auto has=1F lacks=0F with=M,T,L", ["E052-00362E"]),
    "THE MANTLE": ("auto stage=6-12 has=18 with=M,L", ["E052-003F0F"]),
    "THE AXE": ("auto stage=6-12 has=0F with=M,T,L before=ICE", ["E052-0046CF"]),
    "HE IS DEAD": ("auto stage=13 with=M,T,L", ["E052-006490"]),
    # talks
    "THE SWORD": ("stage=0", ["E052-000230"]),
    "THE STREET": ("stage=0 has=38 lacks=33", ["E052-0003E3"]),
    "AT NIGHT": ("stage=4 with=M,L", ["E052-001541"]),
    "THE HERO": ("stage=2 with=M,T", ["E052-000C07"]),
    "THE LESSON": ("stage=2 lacks=36 with=M", ["E052-000B7F"]),
    "ROBOT COPS": ("stage=4 with=M,L after=AT_NIGHT", ["E052-001618"]),
    "THE MIND": ("stage=4 with=M,T,L", ["E052-0014B2"]),
    "COUNTING": ("stage=5 with=M,T", ["E052-001D6F"]),
    "THE CELL": ("stage=5 with=M,T", ["E052-001955"]),
    "SAND": ("stage=6-12 lacks=1F,0F with=M,T", ["E052-002A08"]),
    "ICE": ("stage=6-12 world=2 with=M", ["E052-004865"]),
    "TWO VILLAGES": ("stage=6-12 world=2 has=18 with=M,T,L", ["E052-004B1F"]),
    "COLD TEA": ("stage=6-12 world=2 has=2F lacks=31 with=M,T,L", ["E052-005AB0"]),
    "THE MASTER": ("stage=6-12 lacks=18 with=M,T,L after=TAJIM", ["E052-003C4B"]),
    "LACONIA": ("stage=6-12 world=1 lacks=3A with=M", ["E052-002804"]),
    "A BLUE ONE": ("stage=6-12 has=30 lacks=3C with=M", ["E052-0056CE"]),
    "THE BERRIES": ("has=31 with=M,T,L", ["E052-005CE7"]),
    "AFTERWARDS": ("stage=6-12 has=3C with=M,T,L after=THE_DARK_HOUSE", ["E052-0057FA"]),
    "THE DARK HOUSE": ("stage=6-12 has=3C with=M,T,L", ["E052-006272"]),
    "ROAD PASS": ("stage=0 has=33 lacks=34", ["E052-00044A"]),
    "PASSPORT": ("stage=0 has=33 lacks=34 after=ROAD_PASS", ["E052-0004C2"]),
    "THE MERCHANT": ("stage=0 has=34", ["E052-00053A"]),
    "SHORTCAKE": ("stage=2 has=36 with=M", ["E052-000D05"]),
    "EPPI": ("stage=2 lacks=2D with=M,T", ["E052-000887"]),
    "SUMMARY": ("stage=2 lacks=2D,36 with=M,T after=EPPI", ["E052-00097C"]),
    "THE DOCTOR": ("stage=4 with=M", ["E052-0017C3"]),
    "GALOOT": ("stage=5 with=M", ["E052-0019DE"]),
    "SCRAP": ("stage=5 lacks=2C,32 with=M,T", ["E052-001DEA"]),
    "POLYMETERAL": ("stage=5 has=2C lacks=32 with=M,L", ["E052-001E89"]),
    "POISON GAS": ("stage=6-12 lacks=3B,1F with=T", ["E052-002C69"]),
    "MOTAVIANS": ("stage=6-12 has=3B lacks=1F with=M,T,L", ["E052-0030A5"]),
    "TAJIM": ("stage=6-12 lacks=18 with=M,T,L", ["E052-0036D7"]),
    "THE ELDER": ("stage=6-12 has=31 with=T", ["E052-0060BE"]),
    "PALACE": ("stage=13 with=M,T,L", ["E052-006593"]),
    # quest: the Numeros family, ten brothers and sisters all over Algol
    "TRES": ("auto town=0B stage=5-12", ["E013-0019C0"]),
    "UNO": ("auto town=04 after=TRES pays=1000", ["E002-003A3F"]),
    "DOS": ("auto town=04 after=UNO pays=1000", ["E002-003E88"]),
    "TRES THANKS": ("auto town=0B after=DOS pays=1000", ["E013-001AD6", "E013-001B7B"]),
    "SEIS": ("auto town=0A with=M after=TRES_THANKS", ["E016-00378D"]),
    "NUEVE": ("auto town=06 with=M after=SEIS pays=3000", ["E003-001B80"]),
    "SIETE": ("auto town=0F with=M after=TRES_THANKS", ["E033-0023AF"]),
    "OCHO": ("auto town=13 with=M after=SIETE pays=3000", ["E040-0018AB"]),
    "CINCO": ("auto town=0C with=M after=NUEVE pays=2000", ["E019-000D8D"]),
    "REUNION": ("hint town=0B stage=13 after=TRES_THANKS", ["E013-001CC2"]),
    # quest: the book of Phil, after Medusa
    "THE BOTTLE": ("auto stage=6-12 town=06 has=0F with=M", ["E003-001231"]),
    "SHARISSA": ("auto town=04 with=M after=THE_BOTTLE pays=5000", ["E002-00359F", "E002-003651"]),
    # the next goal
    "TO SHION": ("hint stage=0", ["E052-0001E4"]),
    "TO TYLON": ("hint stage=1 with=M", ["E052-00071A"]),
    "TO THE KEY": ("hint stage=2 lacks=2D with=M", ["E052-000CA0"]),
    "TO THE GOVERNOR": ("hint stage=2 with=M", ["E052-000DFF"]),
    "TO LUTZ": ("hint stage=3 with=M", ["E052-00107D"]),
    "TO LUVENO": ("hint stage=4 with=L", ["E052-001745"]),
    "TO THE DOCTOR": ("hint stage=5 has=32 with=M,T", ["E052-0023A6"]),
    "TO HAPSBY": ("hint stage=5", ["E052-002374"]),
    "TO THE SEA": ("hint stage=6-12 lacks=22 with=M,T,L", ["E052-002D2E"]),
    "TO THE MIST": ("hint stage=6-12 lacks=3B,1F with=M,T", ["E052-002FD4"]),
    "TO SOPIA": ("hint stage=6-12 has=3B lacks=1F with=M,T,L", ["E052-0031FA"]),
    "TO MEDUSA": ("hint stage=6-12 has=1F lacks=0F with=M,T", ["E052-0042EF"]),
    "TO THE DRAGON": ("hint stage=6-12 lacks=3A with=M", ["E052-002804"]),
    "TO THE FLAME": ("hint stage=6-12 lacks=2F with=M", ["E052-005662"]),
    "TO THE PRISM": ("hint stage=6-12 has=2F lacks=31 with=M,T,L", ["E052-005AB0"]),
    "TO DAMOA": ("hint stage=6-12 lacks=3C with=T", ["E052-0061F4"]),
    "TO THE CASTLE": ("hint stage=6-12 has=3C with=M,T", ["E052-006136"]),
    "TO THE END": ("hint stage=13 with=M", ["E052-0067C0"]),
}, 2: {
    # scenes
    "MORNING": ("auto first stage=0 place=04 with=1", ["E001-000992"]),
    "CALL RUDO": ("stage=1 place=17-1A with=1 absent=2,124", ["E001-000F2A"]),
    "CALL AMY": ("auto stage=1 place=17-1A need=2 absent=124", ["E001-001226"]),
    "CALL HUGH": ("auto stage=1 need=124", ["E001-0013FA"]),
    "CALL ANNA": ("auto stage=2 place=0D with=1", ["E007-000E88"]),
    "CALL KAIN": ("stage=4 place=08 absent=4,11", ["E001-002A3E"]),
    "CALL SHIR": ("auto stage=4 place=13 absent=4,11", ["E001-002A8A"]),
    "TEIM": ("auto stage=2 with=1", ["E001-00153E"]),
    "RECORDER": ("auto stage=3 place=32-35", ["E001-001D92"]),
    "CLIMATROL DOOR": ("auto stage=4 place=36 with=1", ["E001-002CA6"]),
    "EMPTY CHAIR": ("auto stage=4 place=13 need=11 absent=4", ["E001-002AC6"]),
    "WANTED": ("stage=4 need=11 absent=4", ["E001-002B06"]),
    "PALM": ("stage=8 place=00", ["E001-0034BE"]),
    "DEZO": ("auto stage=4 place=12 need=4", ["E001-002B9A"]),
    "LUTZ": ("auto stage=10 place=10-11", ["E001-0035E2"]),
    "LAST NIGHT": ("auto stage=11 place=10-11", ["E001-0035A2"]),
    "WHO IS THIS": ("auto stage=9 place=10-11", ["E001-003532"]),
    # Shelley is found in the Control Tower
    "NOAH": ("auto stage=6 place=3E", ["E018-000E44"]),
    "NOAH NEI": ("auto stage=6 place=3F after=NOAH", ["E018-001406"]),
    "SHELLEY SAFE": ("stage=6 after=NOAH", ["E001-003012"]),
    # talks
    "SHELLEY": ("stage=0 with=1", ["E001-000B0A"]),
    "BADGE": ("stage=2 place=32-35", ["E001-001C7A"]),
    "RUDO AND TEIM": ("stage=1 place=17-1A absent=2,124", ["E001-000ECE"]),
    "RUDO LAB": ("stage=1 place=1B-1D absent=124", ["E001-0012AA"]),
    "RUDO DAM": ("stage=1 place=0D absent=124", ["E001-001436"]),
    "RUDO": ("stage=1 place=05 with=2 absent=2,124", ["E001-000E47"]),
    "RUDO SNOW": ("stage=4 place=12 with=2", ["E002-0002A7"]),
    "AMY": ("stage=2", ["E001-0014B2"]),
    "AMY AT NIGHT": ("stage=2-3 with=3", ["E001-0019FB"]),
    "AMY PALM": ("stage=4 place=12 with=3", ["E002-0002FF"]),
    "HUGH": ("stage=2", ["E001-0019A2"]),
    "HUGH PAPERS": ("stage=4 place=12 with=4", ["E002-00034F"]),
    "HUGH MOSS": ("stage=4 place=13 need=11 with=4", ["E016-0007F7"]),
    "ANNA ARIMA": ("stage=4 place=12 with=5", ["E002-0003AB"]),
    "ANNA": ("stage=3 place=04", ["E001-001DF6"]),
    "ANNA THIEF": ("stage=4 place=13 need=11 with=5", ["E016-000837"]),
    "KAIN": ("stage=4 place=00 absent=4,11", ["E001-0026E6"]),
    "KAIN SHIP": ("auto place=09 with=6", ["E015-0027DC"]),
    "KAIN WRENCH": ("stage=4 place=12 with=6", ["E002-000417"]),
    "SHIR": ("stage=4 place=12 with=7", ["E002-00046F"]),
    "SHIR SPOON": ("stage=4 place=13 need=11 with=7", ["E016-0008CF"]),
    "SHIR SNOW": ("stage=7 place=41-42 with=7", ["E023-00135E"]),
    "NEI RUDO": ("stage=1 place=05 with=1 absent=2,124", ["E001-000BFF"]),
    "NEI AMY": ("stage=1 place=00 with=1 absent=2,124", ["E001-000CCA"]),
    "NEI ANNA": ("stage=4 place=00 with=1 absent=4,11", ["E001-002257"]),
    "RUDO AMY": ("stage=1 place=17-1A with=2 absent=2,124", ["E001-00102E"]),
    "HUGH ANNA": ("stage=7 place=41-42 with=4", ["E023-000CA6"]),
    "KAIN SHIR": ("stage=7 place=41-42 with=6", ["E023-001146"]),
    "RUDO KAIN": ("stage=7 place=41-42 with=2", ["E023-00086A"]),
    "AMY SHIR": ("stage=7 place=41-42 with=3", ["E023-000A86"]),
    "GAILA AMIA": ("stage=7 place=41-42 with=5", ["E023-000EC8"]),
    "MOVING": ("stage=7 place=41-42", ["E001-00321E"]),
    "NEI AND RUDGER": ("stage=1-4 place=04 with=1,2", ["E003-00BAD4"]),
    "TREE NEI": ("stage=4 place=13 need=11 with=1", ["E016-00072F"]),
    "TREE RUDGER": ("stage=4 place=13 need=11 with=2", ["E016-000767"]),
    "TREE ANNE": ("stage=4 place=13 need=11 with=3", ["E016-0007BF"]),
    "TREE KEINZ": ("stage=4 place=13 need=11 with=6", ["E016-000887"]),
    "SEA NEI": ("stage=4 place=12 with=1", ["E002-000253"]),
    "TUBE": ("stage=3 need=3", ["E001-001F76"]),
    "ZEMA": ("stage=3 place=07", ["E001-002376"]),
    "OPTANO": ("stage=2 place=00-0D", ["E001-001ABA"]),
    "MUSIK": ("stage=2-6 place=06", ["E001-001AFE"]),
    "NEI SWORD": ("stage=11 need=108", ["E001-00362A"]),
    # what the Governor knows about them
    "FILE RUDGER": ("auto stage=1-6 place=04 with=2", ["E003-003EAC"]),
    "FILE ANNE": ("auto stage=1-6 place=04 with=3", ["E003-003FCC"]),
    "FILE HUEY": ("auto stage=1-6 place=04 with=4", ["E003-004A38"]),
    "FILE AMIA": ("auto stage=1-6 place=04 with=5", ["E003-004D28"]),
    "FILE KEINZ": ("auto stage=1-6 place=04 with=6", ["E003-0050DC"]),
    "FILE SILKA": ("auto stage=1-6 place=04 with=7", ["E003-005420"]),
    # Teim on the way to her father
    "LEAH": ("auto stage=1 place=04 need=124", ["E003-009E24"]),
    "PAT": ("stage=1 place=04 need=124", ["E003-00AAD4"]),
    "TEIMS FATHER": ("stage=1 need=124", ["E001-0012DA"]),
    # quest: the ring for Enos's granddaughter
    "ENOS": ("auto stage=3-4 place=07", ["E012-003960", "E012-003B3C"]),
    "NANETTE": ("auto stage=3-4 place=08 after=ENOS", ["E014-002C80"]),
    "ENOS BACK": ("auto stage=3-6 place=07 after=NANETTE gives=19", ["E012-003E00"]),
    "MOTAVIAN": ("auto stage=3-6 place=08 after=ENOS_BACK gives=22", ["E014-001B7B"]),
    "WEDDING": ("auto stage=5-6 place=07 after=ENOS_BACK", ["E012-003E7C"]),
    "NO GUESTS": ("auto stage=8-11 place=08 after=NANETTE", ["E014-002DC8"]),
    "TO NANETTE": ("hint stage=3-4 after=ENOS before=NANETTE", ["E001-00240A"]),
    "THE LETTER": ("hint stage=3-6 after=NANETTE before=ENOS_BACK", ["E001-0024F6"]),
    # the next goal
    "TO ARIMA": ("hint stage=0", ["E001-000B9A"]),
    "TO SHURE": ("hint stage=1", ["E001-000DFA"]),
    "TO THE LAB": ("hint stage=2", ["E001-001B42"]),
    "TO THE SEA": ("hint stage=3", ["E001-001E7A"]),
    "TO UZO": ("hint stage=4", ["E001-002C56"]),
    "TO PASEO": ("hint stage=5", ["E001-002EAE"]),
    "TO THE DAMS": ("hint stage=6", ["E001-002FB6"]),
    "TO THE SKY": ("hint stage=7 place=41-42", ["E001-00309A"]),
    "TO DEZO": ("hint stage=8", ["E001-003506"]),
    "TO THE MANSION": ("hint stage=9", ["E001-003506"]),
    "TO THE WEAPONS": ("hint stage=10", ["E001-00355E"]),
    "TO THE SHIP": ("hint stage=11", ["E001-00366E"]),
    # great moments: the scene of the remake in front of the text of the game
    "ARRIVES RUDGER": ("event text=91C tail=1", ["Rudger:E003-00B7EC"]),
    "ARRIVES ANNE": ("event text=91E tail=1", ["Anne:E003-00BBA0"]),
    "ARRIVES HUEY": ("event text=91F tail=1", ["Huey:E003-00BE08"]),
    "ARRIVES AMIA": ("event text=921 tail=1", ["Amia:E003-00C078"]),
    "ARRIVES KEINZ": ("event text=923 tail=2 noflag=37", ["Keinz:E003-00C434"]),
    "ARRIVES SILKA": ("event text=925 tail=1 noflag=37", ["Silka:E003-00C8E4"]),
    "SILKA RETURNS": ("event text=928 tail=1", ["E003-00CCFB"]),
    "BRIEFING": ("event text=1101 tail=1", ["E003-001B50"]),
    "RECORDER BACK": ("event text=1107 tail=2", ["E003-0041E0"]),
    "FLOOD GONE": ("event text=110A tail=1 gone", ["E003-0055F8"]),
    "FLOOD": ("event text=110A tail=1", ["E003-0061F8"]),
    "FREE AGAIN": ("event text=1111 tail=1", ["E003-006FC0"]),
    "SCAR": ("event text=1801 tail=1 with=1", ["E007-00069A"]),
    "TEIM TOWER": ("event text=1807 tail=1", ["E006-00036F[0:7]"]),
    "TEIM LETTER": ("event text=1808 tail=1", ["E006-00036F[7:]", "E006-00059E"]),
    "NEIFIRST": ("event text=180A tail=1", ["E017-000FAC[0:8]"]),
    "NEIFIRST ACCUSES": ("event text=180C tail=1 with=1", ["E017-000FAC[8:]"]),
    "NEI ANSWERS": ("event text=180F tail=1 with=1", ["E017-0015AC"]),
    "NEI FALLS": ("event text=1826 tail=1 gone", ["E017-002A3C"]),
    "CLIMATROL SHAKES": ("event text=1824 tail=1", ["E017-002CB2"]),
    "GAILA MOVES": ("event text=1811 tail=1", ["E023-001667"]),
    "MOTHER BRAIN": ("event text=1814 tail=1", ["E070-0011D0"]),
    "MOTHER BRAIN LAUGHS": ("event text=1816 tail=1", ["E070-001414"]),
    "NOAH VOICE": ("event text=1819 tail=1", ["E070-001A14", "E070-001A8A", "E070-001AB4"]),
    "LAST FIGHT": ("event text=1820 tail=1", ["E070-0024E8"]),
    # lines of the game with other words
    "TEXT 1105": (None, ["E003-003DD4", "E003-003E54"]),
    "TEXT 1810 question": (None, ["E017-002DF7"]),
}}


# ---- the discs ----


def event_file(path):
    """EVENT.DAT itself, or out of an image with sectors of 2352 bytes (mode 2, form 1)."""
    if os.path.basename(path).upper().endswith("EVENT.DAT"):
        with open(path, "rb") as file:
            return file.read()
    with open(path, "rb") as image:
        def sectors(first, size):
            data = bytearray()
            for number in range((size + 2047) // 2048):
                image.seek((first + number) * 2352 + 24)
                data += image.read(2048)
            return bytes(data[:size])

        root = sectors(16, 2048)[156:190]
        folder, at = sectors(*struct.unpack("<I4xI", root[2:14])), 0
        while at < len(folder):
            length = folder[at]
            if not length:
                at = (at // 2048 + 1) * 2048
                continue
            entry, at = folder[at:at + length], at + length
            if entry[33:33 + entry[32]].split(b";")[0] == b"EVENT.DAT":
                return sectors(*struct.unpack("<I4xI", entry[2:14]))
    raise ValueError(f"{path}: no EVENT.DAT on this disc")


def unpack(member):
    """"CM", size, size of the packed data, that data, and behind it one bit for each step: 0 = a byte, 1 = length and distance."""
    if member[:2] != b"CM":
        return member
    size, packed = struct.unpack_from("<II", member, 2)
    at, flags, step, out = 10, 10 + packed, 0, bytearray()
    while len(out) < size:
        if member[flags + (step >> 3)] >> (step & 7) & 1:
            word = member[at] | member[at + 1] << 8
            at += 2
            for _ in range((word >> 12) + 3):
                out.append(out[-(word & 0xFFF) - 1] if (word & 0xFFF) < len(out) else 0)
        else:
            out.append(member[at])
            at += 1
        step += 1
    if at != 10 + packed:
        raise ValueError("a member of EVENT.DAT is damaged")
    return bytes(out[:size])


class Disc:
    def __init__(self, game, path):
        data = event_file(path)
        if hashlib.sha256(data).hexdigest() != EVENT_SHA256[game]:
            raise ValueError(f"{path}: this is not {EDITION[game]}")
        places = struct.unpack_from(f"<{struct.unpack_from('<I', data)[0]}I", data, 4)
        self.packed = [data[2048 * start:2048 * end] for start, end in zip(places, (*places[1:], len(data) // 2048))]
        self.members = {}

    def record(self, member, at):
        """The bytes of a text up to its end, 25 5C."""
        if member not in self.members:
            self.members[member] = unpack(self.packed[member])
        data, here = self.members[member], at
        while data[here:here + 2] != b"%\\":
            here += (3 if data[here + 1] == 0x33 else 2) if data[here] == 0x63 else 2 if data[here] in (0x23, 0x25) else 1
        return data[at:here + 2]


# a name in colour in front of what somebody says: c1 NAME c7 @, now and then with other colours inside
KEEPER = re.compile(rb"c[16]((?:[\xa0-\xfe])+?)c7\xa0?@")          # those who have no name, but a shop
NAME = re.compile(rb"c1((?:[\xa0-\xfe]|c[1-6])+?)c7@")


def turns_of(record, first=None):
    """[(speaker, text)]; line breaks, colours, pages and changes of a face are left out."""
    turns, speaker, words, at = [], first, "", 0

    def finish():
        if speaker is not None and words.strip():
            turns.append((speaker, " ".join(words.split())))

    while at < len(record):
        code = record[at]
        name = NAME.match(record, at) if code == 0x63 else None
        if not name and not at and first is None:
            name = KEEPER.match(record)
        if name:
            finish()
            speaker, words = "".join(chr(c - 128) for c in re.sub(rb"c[1-6]", b"", name.group(1))).strip(), ""
            at = name.end()
        elif code == 0x63:
            at += 3 if record[at + 1] == 0x33 else 2      # a colour, or a small picture in front of a word
        elif code in (0x25, 0x23):                        # a page, or: # face, and perhaps an expression
            words += " "
            at += 3 if code == 0x23 and 0x30 <= record[at + 2] <= 0x39 else 2
        elif code == 0x76:                                # the picture of a note in front of "Musik"
            at += 1
        elif code == 0x92:
            words += "\u00e9"
            at += 1
        elif code == 0x40 or code >= 0xA0:
            words += " " if code == 0x40 else chr(code - 128)
            at += 1
        else:
            raise ValueError(f"the letter {code:02X} has no counterpart in the games")
    finish()
    return turns


def pick(disc, where):
    """[(id, speaker, text, bytes of the record)] for one entry of SCENES"""
    first, _, place = where.rpartition(":") if re.match(r"[A-Z][a-z]+:", where) else (None, "", where)
    found = re.fullmatch(r"E(\d{3})-([0-9A-F]{6})(?:\[(\d*):(\d*)\])?", place)
    record = disc.record(int(found.group(1)), int(found.group(2), 16))
    turns = list(enumerate(turns_of(record, first)))
    start, end = (int(found.group(i)) if found.group(i) else None for i in (3, 4))
    chosen = turns[start:end]
    if not chosen:
        raise ValueError(f"{where}: nothing is said here")
    return [(f"{found.group(1)}-{found.group(2)}-{number}", speaker, text, record) for number, (speaker, text) in chosen]


def people_of(game, disc, entries, evidence):
    """generation_people.py as the pack has it.  entries and evidence grow."""
    people = {}
    for line in PEOPLE[game].strip().split("\n"):
        if line.startswith("#"):
            continue
        number, member, *places = line.split()
        words = []
        for place in places:
            place, _, when = place.partition("@")
            when = " ".join("stage=" + word if word[0].isdigit() else word for word in when.split("&") if word)
            turns = None
            if place != "=":
                turns = []
                name, _, place = place.rpartition(":")
                place = (name + ":" if name else "") + (place if "-" in place else f"{member}-{int(place, 16):06X}")
                for id, speaker, text, record in pick(disc, place):
                    id = f"G{game}-E{id}"
                    entries[id] = text
                    turns.append({"id": id, "speaker": speaker})
                    evidence.append({"slot": "PEOPLE " + number.strip("?"), "id": id, "speaker": speaker, "record_sha256": hashlib.sha256(record).hexdigest()})
            words.append({"when": when, "turns": turns})
        people[number.strip("?")] = {"words": words, "question": number.endswith("?")}
    return people


def main():
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    out = sys.argv[3] if len(sys.argv) == 4 else os.path.join(HERE, "..", "private_generation")
    sys.path.insert(0, os.path.join(HERE, "..", "source", "ingame"))
    import gen_script

    os.makedirs(out, exist_ok=True)
    pack = {"version": 1, "games": {}}
    for game, path in ((1, sys.argv[1]), (2, sys.argv[2])):
        disc, entries, mapping, conditions, evidence = Disc(game, path), {}, {}, {}, []
        slots = [name for name, _, _ in gen_script.read_script(f"generations_ps{game}.txt")]
        if set(SCENES[game]) - set(slots):
            raise ValueError(f"no such entries: {sorted(set(SCENES[game]) - set(slots))}")
        for slot in slots:
            when, places = SCENES[game].get(slot, (None, None))
            mapping[slot] = None
            if places is None:
                continue
            mapping[slot] = []
            for number, speaker, text, record in (turn for place in places for turn in pick(disc, place)):
                number = f"G{game}-E{number}"
                entries[number] = text
                who = PORTRAITS.get(speaker, speaker) if game == 2 else speaker
                mapping[slot].append({"id": number, "speaker": None if slot.startswith("TEXT ") else who})
                evidence.append({"slot": slot, "id": number, "speaker": speaker, "record_sha256": hashlib.sha256(record).hexdigest()})
            conditions[slot] = when or "line"
        people = people_of(game, disc, entries, evidence)
        export = json.dumps({"edition": EDITION[game], "entries": [{"id": key, "text": text} for key, text in entries.items()]},
                            indent=1).encode()
        for name, data in ((f"G{game}.json", export), (f"G{game}-evidence.json", json.dumps(evidence, indent=1).encode())):
            with open(os.path.join(out, name), "wb") as file:
                file.write(data)
        pack["games"][str(game)] = {"source": f"G{game}.json", "sha256": hashlib.sha256(export).hexdigest(), "mapping": mapping,
                                    "conditions": conditions, "people": people}
        used = sum(turns is not None for turns in mapping.values())
        print(f"PS{game}: {sum(len(entry['words']) for entry in people.values())} answers for {len(people)} texts of people in towns")
        print(f"PS{game}: {used} of {len(slots)} entries, {len(entries)} turns, {sum(map(len, entries.values()))} letters; "
              f"empty: {', '.join(slot for slot in slots if mapping[slot] is None) or 'none'}")
    with open(os.path.join(out, "pack.json"), "w", encoding="utf-8") as file:
        json.dump(pack, file, indent=1)


if __name__ == "__main__":
    main()
