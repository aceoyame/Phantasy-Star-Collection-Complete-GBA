"""ps3_improved.py - Phantasy Star III, SCRIPT: IMPROVED: packs the texts of ps3_improved.txt and puts them into the ROM.

A text is packed with pairs of letters (gen_script.py); names that the option NAMES changes are one letter from 1 on.  The pieces go
into small unused places all over the old cartridge image of PSIV, the same ones in both ROMs.  ps3_improved.c finds, unpacks and
breaks them when the game begins to tell one.
"""
import collections
import os
import re
import struct

HERE = os.path.dirname(os.path.abspath(__file__))
TEXTS = os.path.join(HERE, "ps3_improved.txt")
STORY = 0x080F8185                                        # the first text; the others are at lower addresses
# in the order of names[] in ps3_improved.c
NAMES = ("Rhys", "Maia", "Wren", "Thea", "Sari", "Nial", "Laya", "Gwyn", "Alair", "Ryan", "Sean", "Crys", "Adan", "Aron", "Kara",
         "Layan", "Layans")
JAPANESE_NAMES = ("Kein", "Marlena", "Searren", "Lann", "Lynn", "Lane", "Laia", "Laia", "Luise", "Dan", "Shiin", "Noin", "Fuin", "Ruin",
                  "Luna", "Laian", "Laians")
CAPITALS, INSERTED_NAME, INSERTED_NUMBER = "\x1e", "\x1c", "\x1d"
FIRST_PAIR, PAIRS = 0x80, 128


def read_texts():
    """[(distance from STORY, letters)]"""
    def code(match):
        word = match.group(1)
        if ":" in word:
            kind, number = word.split(":")
            return {"NAME": INSERTED_NAME, "NUM": INSERTED_NUMBER}[kind] + number[1]
        name = word.capitalize()
        return (CAPITALS if word != name else "") + chr(1 + NAMES.index(name))

    found = {}
    with open(TEXTS, encoding="utf-8") as file:
        for line in file:
            if line.startswith("#") or not line.strip():
                continue
            address, text = line.rstrip("\n").split(" ", 1)
            found[STORY - int(address, 16)] = re.sub(r"\{([^}]+)\}", code, text)
    return sorted(found.items())


# For the desktop version, which has the finished texts in its copy of the cartridge.  The same rules as in ps3_text() of ps3_improved.c.
LINE, NEXT_LINE, NEXT_PAGE, INSERT_NAME, INSERT_NUMBER, END = 24, 0xF8, 0xEC, 0xE8, 0xE4, 0xFC


def finished(text, japanese):
    """The letters of the game for a text of read_texts(), with the names of one language and the ends of lines."""
    out, column, breaks = bytearray(), 0, 0
    for word in text.split(" "):
        letters, width, capitals, at = bytearray(), 0, False, 0
        while at < len(word):
            letter = word[at]
            at += 1
            if letter == CAPITALS:
                capitals = True
            elif letter in (INSERTED_NAME, INSERTED_NUMBER):
                letters += bytes([INSERT_NAME if letter == INSERTED_NAME else INSERT_NUMBER, int(word[at])])
                width += 6 if letter == INSERTED_NAME else 3
                at += 1
            elif letter < " ":
                name = (JAPANESE_NAMES if japanese else NAMES)[ord(letter) - 1]
                letters += (name.upper() if capitals else name).encode("ascii")
                width += len(name)
                capitals = False
            else:
                letters += letter.encode("ascii")
                width += 1
        if column and column + 1 + width > LINE:
            out.append(NEXT_PAGE if breaks else NEXT_LINE)
            breaks += 1
            column = 0
        elif column:
            out += b" "
            column += 1
        out += letters
        column += width
    return bytes(out) + bytes([END])


def find_pairs(texts):
    """The 128 pairs that save most."""
    words = collections.Counter(tuple(word.encode("ascii")) for text in texts for word in re.findall(r"[^ ]* ?", text) if word)
    pairs = []
    while len(pairs) < PAIRS:
        counts = collections.Counter()
        for word, often in words.items():
            for pair in zip(word, word[1:]):
                counts[pair] += often
        pair = min(counts.items(), key=lambda item: (-item[1], item[0]))[0]
        new = FIRST_PAIR + len(pairs)
        pairs.append(pair)
        shorter = collections.Counter()
        for word, often in words.items():
            shorter[join(word, pair, new)] += often
        words = shorter
    return pairs


def join(word, pair, new):
    out, at = [], 0
    while at < len(word):
        if word[at:at + 2] == pair:
            out.append(new)
            at += 2
        else:
            out.append(word[at])
            at += 1
    return tuple(out)


def packed():
    """(pairs, [(distance, bytes)])"""
    texts = read_texts()
    pairs = find_pairs([text for _, text in texts])
    out = []
    for distance, text in texts:
        word = tuple(text.encode("ascii"))
        for number, pair in enumerate(pairs):
            word = join(word, pair, FIRST_PAIR + number)
        out.append((distance, bytes(word) + b"\0"))
    return pairs, out


# The game keeps the place in a text as an address of the original while the player reads a page.  The collection lets addresses in
# these rooms alone, because its own texts are there: (start, end), rising, 0 at the end.  The buffer of ps3_improved.c comes first.
KNOWN_ROOMS, BUFFER = 0x08263748, (0x0203C000, 0x0203C600)


def known_rooms(rom, pointer):
    at = int.from_bytes(pointer, "little")
    while any(rom.read(at, 4)):
        yield struct.unpack("<2I", rom.read(at, 8))
        at += 8


def place(rom, rooms, at, end):
    """Writes the texts into the rooms (start, end) and the list for ps3_improved.c to "at".  Returns the bytes of both, and the
    rooms that are left."""
    pairs, texts = packed()
    free = sorted([start, stop] for start, stop in rooms)
    places = {}
    for distance, data in sorted(texts, key=lambda item: -len(item[1])):       # each into the smallest room that is large enough
        room = min((r for r in free if r[1] - r[0] >= len(data)), key=lambda r: r[1] - r[0], default=None)
        if room is None:
            raise ValueError(f"no room for a text of {len(data)} bytes")
        places[distance] = room[0]
        rom.replace(room[0], rom.read(room[0], len(data)), data)
        room[0] += len(data)
    table = b"".join(bytes(pair) for pair in pairs)
    table += struct.pack("<I", len(texts)) + b"".join(struct.pack("<I", places[distance]) for distance, _ in texts)
    table += b"".join(struct.pack("<H", distance) for distance, _ in texts)
    table += bytes(-len(table) % 4)
    old_list = rom.read(KNOWN_ROOMS, 4)
    rom.replace(KNOWN_ROOMS, old_list, struct.pack("<I", at + len(table)))
    table += b"".join(struct.pack("<2I", *room) for room in (BUFFER, *known_rooms(rom, old_list))) + bytes(4)
    if at + len(table) > end:
        raise ValueError(f"the list of the texts of III needs {len(table)} bytes, there is room for {end - at}")
    rom.replace(at, rom.read(at, len(table)), table)
    return sum(len(data) for _, data in texts), len(table), [tuple(room) for room in free if room[1] > room[0]]
