#!/usr/bin/env python3
"""Stage the included Generations tables or compile replacement dialogue.

    python3 gen_script.py --out OUT
    python3 gen_script.py --pack dialogue/pack.json --out OUT

The texts are packed: a byte from 80h on stands for two others (byte pair encoding), which saves almost half of the room.
gen_page() in generations.c is the other side.
"""
import argparse
import collections
import hashlib
import heapq
import json
import os
from pathlib import Path
import re
import textwrap
import script_pack

HERE = os.path.dirname(os.path.abspath(__file__))
FIRST_PAIR, PAIRS = 0x80, 128
ROOM_ONE = 9100                                           # of .gen in install.py, without the pairs: the other texts go elsewhere
MOST_SEEN = {1: 56, 2: 80}                                # bits that remember what was heard, see generations.h and gen_ps2.c

# While lines are broken, a name stands in the text as one private letter and invisible ones up to its full length.
PRIVATE, FILLER, NAME_LENGTH = 0xE000, "\u2060", 4
NAME_CODES = {"H": 0x10, "C": 0x0E, "D": 0x0F}            # expand_letter() in scene.c
SPEAKERS = {"Commander": 23}                              # numbers of portraits, ps2_portraits.h
THINGS = {1: {0x24: "Cola", 0x25: "Burger"}, 2: {17: "Monomate", 18: "Dimate", 19: "Trimate", 21: "Star Mist", 22: "Moon Dew"}}   # that a talk may give
SPEAKER_SECOND, SPEAKER_THIRD, SPEAKER_NONE = "x", "y", "-"

FAR_TEXT = 0x8000                                         # in the place of a text: the rest is its number in gen_far
FIRST_LONG_PAIR, LONG_PAIRS = 0x100, 2400                 # for the people in the towns: people_page() in generations.c
SECOND_GAME = 0x8000                                      # in the number of a text in the list of the people in the towns: II
GO_ON = 0x1F                                              # in a packed text: it goes on in another room, see place_far_texts()

AUTO, HINT, GONE, FIRST, TWO, QUESTION, DISABLED, EVENT = 1, 2, 4, 8, 16, 32, 64, 128
# enum RuleKind in generations.h
NEED, ABSENT, AFTER, BEFORE, FLAG, NO_FLAG, TEXT, TAIL, GIVES, PAYS = range(1, 11)
WITH_1 = {"M": 2, "T": 4, "L": 8}
LETTERS_1 = re.compile(r"[A-Za-z0-9 .,;:'\"!?\-\n]*$")
LETTERS_2 = re.compile(r"[A-Za-z0-9 .,;:\"'!?~\-\n\x01-\x07\x0e-\x10]*$")


def read_script(name):
    """[(heading, conditions, pages)]"""
    entries = []
    with open(os.path.join(HERE, name), encoding="utf-8") as script:
        for line in script.read().split("\n"):
            heading = re.match(r"\[(.+?)\] ?(.*)$", line)
            if line.startswith("#"):
                continue
            if heading:
                entries.append((heading.group(1), heading.group(2).split(), [""]))
            elif not line.strip():
                if entries and entries[-1][2][-1]:
                    entries[-1][2].append("")
            else:
                pages = entries[-1][2]
                pages[-1] += (" " if pages[-1] else "") + line.strip()
    return [(name, conditions, [page for page in pages if page]) for name, conditions, pages in entries]


def with_names(text):
    def letter(match):
        name = match.group(1)
        return chr(PRIVATE + (NAME_CODES[name] if name in NAME_CODES else int(name))) + FILLER * (NAME_LENGTH - 1)
    return re.sub(r"\{(.)\}", letter, text)


def break_page(page, length, most, where):
    lines = textwrap.wrap(with_names(page), length, break_on_hyphens=False)
    if len(lines) > most or any(len(line) > length for line in lines):
        raise ValueError(f"{where}: this page does not fit: {page}")
    text = "\n".join(lines).replace(FILLER, "")
    return "".join(chr(ord(c) - PRIVATE) if ord(c) >= PRIVATE else c for c in text)


def bounds(value, base=10):
    first, _, last = value.partition("-")
    return int(first, base), int(last or first, base)


def entry_2(name, conditions, pages):
    """Phantasy Star II: every page begins with a letter for the portrait."""
    given = dict(c.partition("=")[::2] for c in conditions)
    first, last = bounds(given.get("stage", "0-15"))
    place_first, place_last = bounds(given.get("place", "0-ff"), 16)
    party = sum(1 << int(who) for who in given["with"].split(",")) if "with" in given else 0
    flags = sum(bit for word, bit in (("auto", AUTO), ("hint", HINT), ("gone", GONE), ("first", FIRST), ("event", EVENT))
                if word in given)
    out = []
    for page in pages:
        page = page.replace("~", "...")                    # the letters of the windows have no sign for three dots
        speaker, text = SPEAKER_NONE, page
        named = re.match(r"\{(.)\}: |([A-Z]\w+): ", page)
        if named and (named.group(1) or named.group(2) in SPEAKERS):
            who = named.group(1)
            speaker = {"C": SPEAKER_SECOND, "D": SPEAKER_THIRD}.get(who) or \
                chr(0x40 + (SPEAKERS[named.group(2)] if who is None else 0 if who == "H" else int(who)))
        if speaker == SPEAKER_SECOND or "{C}" in page:
            flags |= TWO
        out.append(speaker + break_page(text, 24, 4, name))
    text = "\f".join(out)
    if not LETTERS_2.match(text.replace("\f", "").replace("@", "").replace("_", "")):
        raise ValueError(f"{name}: a letter that the game does not have")
    return (first, last, place_first, place_last, party, flags), text


def text_2(name, conditions, pages):
    """A line of the game itself, replaced.  The game's window has three lines of 24 letters."""
    parts = [break_page(page, 24, 12, name).split("\n") for page in pages]
    text = "\f".join("\n".join(lines[at:at + 3]) for lines in parts for at in range(0, len(lines), 3))
    if not LETTERS_2.match(text.replace("\f", "").replace(":", "_")):
        raise ValueError(f"{name}: a letter that the game does not have")
    if len(text) > 500:
        raise ValueError(f"{name}: {len(text)} letters, there is room for 500")
    return int(name.split()[1], 16), QUESTION if "question" in conditions else 0, text


def entry_1(name, conditions, pages):
    """Phantasy Star I: the speaker stands in the first line of a page."""
    given = dict(c.partition("=")[::2] for c in conditions)
    first, last = bounds(given.get("stage", "0-15"))
    party = sum(WITH_1[who] for who in given["with"].split(",")) if "with" in given else 0
    flags = sum(bit for word, bit in (("auto", AUTO), ("hint", HINT)) if word in given)
    out = []
    for page in pages:
        speaker, text = page.split(": ", 1)
        out.append(speaker + "\n" + break_page(text, 18, 6, name))
    text = "\f".join(out)
    if not LETTERS_1.match(text.replace("\f", "")):
        raise ValueError(f"{name}: a letter that the game does not have")
    world = int(given["town"], 16) if "town" in given else int(given.get("world", "255"))
    has, lacks = (int(given.get(word, "0").split(",")[0], 16) for word in ("has", "lacks"))
    return (first, last, world, party, has, lacks,
            int(given.get("flag", "0"), 16), flags), text


def rules_of(game, words, numbers, name):
    """The conditions that the tables of talks have no room for: [(kind, value)]."""
    rules = []
    base = 16 if game == 1 else 10
    for word in words:
        field, _, value = word.partition("=")
        if game == 1 and field in ("has", "lacks"):       # the first one is in struct Talk1
            rules += [(NEED if field == "has" else ABSENT, int(item, 16)) for item in value.split(",")[1:]]
        elif field in ("need", "absent"):
            rules += [(NEED if field == "need" else ABSENT, int(item)) for item in value.split(",")]
        elif field in ("after", "before"):
            for other in value.split(","):
                other = other.replace("_", " ")
                if other not in numbers:
                    raise ValueError(f"{name}: there is no talk {other}")
                if numbers[other][1] & (HINT | EVENT | DISABLED):
                    raise ValueError(f"{name}: {other} is not remembered")
                rules.append((AFTER if field == "after" else BEFORE, numbers[other][0]))
        elif game == 2 and field in ("flag", "noflag"):
            rules += [(FLAG if field == "flag" else NO_FLAG, int(item, 16)) for item in value.split(",")]
        elif field == "text":
            rules.append((TEXT, int(value, 16)))
        elif field == "tail":
            rules.append((TAIL, int(value)))
        elif field == "gives":
            rules.append((GIVES, int(value, base)))
        elif field == "pays":
            rules.append((PAYS, int(value)))
    return rules


def pack(texts):
    """Joins the most frequent pair of neighbours into one new letter, 128 times.  Returns the pairs and the packed texts."""
    data = [list(text.encode("ascii")) for text in texts]
    pairs = []
    while len(pairs) < PAIRS:
        counts = collections.Counter()
        for text in data:
            before = None
            for pair in zip(text, text[1:]):
                if pair == before:                        # aaa counts once
                    before = None
                    continue
                counts[pair] += 1
                before = pair if pair[0] == pair[1] else None
        if not counts:
            break
        pair, count = min(counts.items(), key=lambda item: (-item[1], item[0]))
        if count < 4:
            break
        new = FIRST_PAIR + len(pairs)
        pairs.append(pair)
        for text in data:
            at = 0
            while at < len(text) - 1:
                if (text[at], text[at + 1]) == pair:
                    text[at:at + 2] = [new]
                at += 1
    return pairs, [bytes(text) for text in data]


def unpack(pairs, data):
    def letters(code):
        return [code] if code < FIRST_PAIR else letters(pairs[code - FIRST_PAIR][0]) + letters(pairs[code - FIRST_PAIR][1])
    return bytes(letter for code in data for letter in letters(code)).decode("ascii")


def pack_people(texts):
    """As pack(), but with codes of 12 bits and a large dictionary.  Returns the pairs and the texts as lists of codes, with a 0 at the end."""
    codes = [ord(letter) for text in texts for letter in text + "\0"]
    after, before = list(range(1, len(codes) + 1)), list(range(-1, len(codes) - 1))
    where = collections.defaultdict(set)                  # pair: the places of its first code

    def pair_at(at):
        return (codes[at], codes[after[at]]) if 0 <= at and after[at] < len(codes) and codes[at] and codes[after[at]] else None

    for at in range(len(codes)):
        where[pair_at(at)].add(at)
    where.pop(None, None)
    heap = [(-len(places), pair) for pair, places in where.items()]          # may be out of date: then it is put back
    heapq.heapify(heap)
    pairs = []
    while len(pairs) < LONG_PAIRS and heap:
        times, pair = heapq.heappop(heap)
        if len(where[pair]) != -times:
            if where[pair]:
                heapq.heappush(heap, (-len(where[pair]), pair))
            continue
        if -times < 4:
            break
        changed = set()
        for at in sorted(where.pop(pair)):
            if pair_at(at) != pair:                       # aaa: the second one is gone
                continue
            second, first = after[at], before[at]
            for place in (first, second):
                old = pair_at(place)
                if old and place in where.get(old, ()):
                    where[old].discard(place)
            codes[at], codes[second] = FIRST_LONG_PAIR + len(pairs), None
            after[at] = after[second]
            if after[at] < len(codes):
                before[after[at]] = at
            for place in (first, at):
                new = pair_at(place)
                if new:
                    where[new].add(place)
                    changed.add(new)
        pairs.append(pair)
        for other in changed:
            heapq.heappush(heap, (-len(where[other]), other))
    packed = [[]]
    for code in codes:
        if code is not None:
            packed[-1].append(code)
            if not code:
                packed.append([])
    return pairs, packed[:-1]


def long_codes(codes):
    """12 bits each, two in three bytes"""
    codes = [*codes, 0] if len(codes) % 2 else codes
    return b"".join((a | b << 12).to_bytes(3, "little") for a, b in zip(codes[::2], codes[1::2]))


def read_people(pairs, codes):
    def letters(code):
        return chr(code) if code < FIRST_LONG_PAIR else "".join(map(letters, pairs[code - FIRST_LONG_PAIR]))
    return "".join(map(letters, codes[:-1]))


def c_bytes(data):
    return "\n".join("    " + ", ".join(str(byte) for byte in data[at:at + 24]) + "," for at in range(0, len(data), 24))


def bundled(out_dir, source=HERE):
    """Check all the built-in tables before replacing even one file in the build directory."""
    source, out_dir = Path(source), Path(out_dir)
    manifest = json.loads((source / "generations_data.json").read_text(encoding="utf-8"))
    data = {}
    for name in ("gen_counts.h", "gen_texts.h", "gen_far.bin"):
        raw = (source / name).read_bytes()
        if name.endswith(".h"):
            raw = raw.replace(b"\r\n", b"\n")
        if hashlib.sha256(raw).hexdigest() != manifest["files"][name]:
            raise ValueError(f"Damaged Generations table {name}. Restore the matching source files.")
        data[name] = raw
    if out_dir.resolve() != source.resolve():
        out_dir.mkdir(parents=True, exist_ok=True)
        for name, raw in data.items():
            (out_dir / name).write_bytes(raw)
        (out_dir / "script-receipt.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    return manifest


def generate(out_dir=HERE, pack_path=None):
    if pack_path is None:
        return bundled(out_dir)
    if Path(out_dir).resolve() == Path(HERE).resolve():
        raise ValueError("Generate replacement tables in a separate output directory")

    routes = {i: read_script(f"generations_ps{i}.txt") for i in (1, 2)}
    replacements, receipt, people = (script_pack.load(pack_path, {i: [r[0] for r in v] for i, v in routes.items()}, THINGS)
                                     if pack_path else ({}, {}, {}))
    people = {number | (SECOND_GAME if game == 2 else 0): text for game, entries in people.items() for number, text in entries.items()}
    first, second, lines = [], [], []
    for game in (1, 2):
        for name, conditions, pages in routes[game]:
            is_line = game == 2 and name.startswith("TEXT ")
            trigger = receipt.get(str(game), {}).get("conditions", {}).get(name)
            if is_line and trigger not in (None, "line"):
                raise ValueError("a line of the game has no conditions: " + name)
            if trigger is not None and not is_line:
                words = trigger.split()
                if ("hint" in conditions) != ("hint" in words) or ("event" in conditions) != ("event" in words):
                    raise ValueError("cannot change saved hint classification")
                formats = [r"auto|hint|stage=[0-9]+(?:-[0-9]+)?|(?:after|before)=[A-Z0-9_]+(?:,[A-Z0-9_]+)*|pays=[0-9]{1,5}",
                           r"world=[0-2]|town=[01]?[0-9A-Fa-f]|with=[MTL](?:,[MTL])*|(?:has|lacks)=[0-9A-Fa-f]{1,2}(?:,[0-9A-Fa-f]{1,2})*"
                           r"|(?:flag|gives)=[0-9A-Fa-f]{1,2}" if game == 1 else
                           r"(?:absent|need)=[0-9]{1,3}(?:,[0-9]{1,3})*|first|gone|place=[0-9A-Fa-f]{1,2}(?:-[0-9A-Fa-f]{1,2})?|with=[0-7](?:,[0-7])*"
                           r"|event|text=[0-9A-Fa-f]{3,4}|tail=[0-4]|gives=[0-9]{1,3}|(?:flag|noflag)=[0-9A-Fa-f]{1,2}(?:,[0-9A-Fa-f]{1,2})*"]
                if not words or any(not any(re.fullmatch(f,w) for f in formats) for w in words):
                    raise ValueError("invalid trigger: " + name)
                fields = [w.split("=", 1)[0] for w in words]
                if len(set(fields)) != len(fields):
                    raise ValueError("duplicate trigger field: " + name)
                values = dict(w.split("=", 1) for w in words if "=" in w)
                for field, base, maximum in (("stage", 10, 15), ("place", 16, 255)):
                    if field in values:
                        lo, hi = bounds(values[field], base)
                        if not 0 <= lo <= hi <= maximum:
                            raise ValueError("reversed/out-of-range trigger: " + name)
                for field in ("with", "need", "absent"):
                    if field in values:
                        items = values[field].split(",")
                        if len(set(items)) != len(items):
                            raise ValueError("duplicate trigger member: " + name)
                for yes, no in (("need", "absent"), ("has", "lacks"), ("after", "before"), ("flag", "noflag")):
                    if set(values.get(yes, "").split(",")) & set(values.get(no, "").split(",")) - {""}:
                        raise ValueError("contradictory quest gates: " + name)
                if "world" in values and "town" in values:
                    raise ValueError("world and town: " + name)
                if ("event" in words) != ("text" in values) or ("tail" in values and "event" not in words):
                    raise ValueError("an event needs the number of a text: " + name)
                if ("pays" in values or "gives" in values) and ("hint" in words or "event" in words):
                    raise ValueError("only a talk that is remembered can give something: " + name)
                if int(values.get("pays", 0)) > 65535 or any(
                        not 1 <= int(item) <= 127 for field in ("need", "absent", "gives") if game == 2 and field in values
                        for item in values[field].split(",")):
                    raise ValueError("invalid quest item: " + name)
                conditions = words
            if game == 1:
                meta, original = entry_1(name, conditions, pages)
            elif is_line:
                number, flags, original = text_2(name, conditions, pages)
                meta = (number, flags)
            else:
                meta, original = entry_2(name, conditions, pages)
            value = replacements.get((game, name), original if pages else None)
            if value is None:
                # Keep the existing index and HINT sort order; disabled entries never play.
                meta = (*meta[:-1], meta[-1] | DISABLED)
                value = ""
            elif (game, name) in replacements and game == 2 and not is_line:
                # Portrait and party availability are explicit in the supplied mapping.
                meta = (*meta[:-1], meta[-1] & ~TWO)
            if is_line:
                lines.append((name, *meta, value))
            else:
                (first if game == 1 else second).append((name, meta, value))
    for game in (1, 2):
        receipt.setdefault(str(game), {"mode": "adapted", "total_routes": len(routes[game])})
    for game, entries in ((1, first), (2, second)):       # those that are heard once come first: their number is their bit
        entries.sort(key=lambda entry: bool(entry[1][-1] & (HINT | EVENT)))
        heard_once = sum(not entry[1][-1] & (HINT | EVENT) for entry in entries)
        if heard_once > MOST_SEEN[game]:
            raise ValueError(f"{heard_once} entries, but only {MOST_SEEN[game]} bits")
        if sum(bool(entry[1][-1] & EVENT) for entry in entries) > 32:
            raise ValueError("more than 32 events: gen2_event() has one bit for each in a word")

    rules = []
    for game, entries in ((1, first), (2, second)):
        numbers = {name: (index, meta[-1]) for index, (name, meta, _) in enumerate(entries)}
        for index, (name, _, _) in enumerate(entries):
            words = receipt[str(game)].get("conditions", {}).get(name, "").split()
            rules += [(game, index, kind, value) for kind, value in rules_of(game, words, numbers, name)]
    texts = [entry[-1] for entry in first + second + lines]
    pairs, packed = pack(texts)
    people_pairs, codes = pack_people(people.values())
    if [read_people(people_pairs, text) for text in codes] != list(people.values()):
        raise ValueError("the words of the people in the towns do not round-trip")
    people = {key: long_codes(text) for key, text in zip(people, codes)}
    dictionary = long_codes([code for pair in people_pairs for code in pair])
    if [unpack(pairs, data) for data in packed] != texts:
        raise ValueError("compressed text does not round-trip")
    depths = {}
    for i, (a, b) in enumerate(pairs):
        depths[FIRST_PAIR + i] = max(depths.get(a, 0), depths.get(b, 0)) + 1
    for i, (a, b) in enumerate(people_pairs):
        depths[FIRST_LONG_PAIR + i] = max(depths.get(a, 0) if a > 255 else 0, depths.get(b, 0) if b > 255 else 0) + 1
    if max(depths.values(), default=0) > 24:
        raise ValueError("pair dictionary exceeds runtime decoder stack")
    digest = hashlib.sha256(json.dumps([receipt, first, second, lines, [[key, data.hex()] for key, data in people.items()]], ensure_ascii=True, sort_keys=True).encode()).hexdigest()
    receipt = {"format": 1, "games": receipt, "pack_sha256": digest if pack_path else None}
    room_one = ROOM_ONE - (40 if pack_path else 0)
    places, near, far = [], b"", []                       # what does not fit into the first room goes into many small ones
    known = {}                                            # the same words for two entries are kept once
    for data in packed:
        if data in known:
            places.append(known[data])
            continue
        known[data] = len(near) if len(near) + len(data) + 1 <= room_one else FAR_TEXT + len(far)
        if len(near) + len(data) + 1 <= room_one:
            places.append(len(near))
            near += data + b"\0"
        else:
            places.append(FAR_TEXT + len(far))
            far.append(data + b"\0")
    if any(GO_ON in data for data in packed):
        raise ValueError("a text has the letter that joins the rooms")

    def rows(entries, start):
        return [f"    {{ {places[start + i]}, {', '.join(str(v) for v in values)} }},  /* {i}: {name} */"
                for i, (name, values, _) in enumerate(entries)]

    marker = 'IN_ROOM(a_mark) const char gen_mark[8] = "PSCGEN1";'
    if pack_path:
        marker = 'IN_ROOM(a_mark) const unsigned char gen_mark[48] = {\n' + c_bytes(b"PSCGEN1\0" + script_pack.MAGIC + bytes.fromhex(digest)) + '\n};'
    out = ["/* Generated by gen_script.py; do not edit. */", "",
           
           "/* art/psc_art.py looks for this word */", marker, "",
           "IN_ROOM(first) static const u8 gen_pairs[][2] = {",
           *("    " + " ".join(f"{{{a},{b}}}," for a, b in pairs[at:at + 12]) for at in range(0, len(pairs), 12)), "};", "",
           f"IN_ROOM(first) static const u8 gen_packed[{len(near)}] = {{", c_bytes(near), "};", "",
           "#ifdef PORTABLE",
           f"static const u8 gen_more[] = {{", c_bytes(b"".join(far) + b"\0"), "};",
           "static const u16 gen_far[] = { " + ", ".join(str(sum(map(len, far[:i]))) for i in range(len(far) + 1)) + " };",
           "static const u8 gen_people_data[] = {", c_bytes(dictionary + b"".join(people.values()) + b"\0"), "};",
           "static const struct People gen_people = { 0, {",
           *(f"    {{ 0x{key:04X}, {len(dictionary) + sum(map(len, list(people.values())[:i]))} }}," for i, key in enumerate(people)), "    { LAST_KEY, 0 }", "} };",
           "#else",
           f"enum {{ gen_far_count = {len(far)} }};             /* there is the address of the list of the people in the towns */",
           f"IN_ROOM(tables) const u32 gen_far[{len(far) + 1}] = {{ {len(far)} }};        /* install.py writes where they are */",
           "#endif", "",
           "IN_ROOM(talks_1) const struct Talk1 gen1_talks[TALKS_1] = {", *rows(first, 0), "};", "",
           "IN_ROOM(talks_2) const struct Talk2 gen2_talks[TALKS_2] = {", *rows(second, len(first)), "};", "",
           "IN_ROOM(talks_2) const struct Line2 gen2_lines[LINES_2] = {",
           *(f"    {{ {places[len(first) + len(second) + i]}, 0x{number:04X}, {flags} }},"
             for i, (_, number, flags, _) in enumerate(lines)), "};"]
    out += ["", f"IN_ROOM(tables) static const struct Rule gen_rules[RULES + 1] = {{",
            *("    { %d, %d, %d, %d }," % rule for rule in rules), "    { 0, 0, 0, 0 }", "};"]
    os.makedirs(out_dir, exist_ok=True)
    with open(os.path.join(out_dir, "gen_texts.h"), "w", encoding="utf-8") as header:
        header.write("\n".join(out) + "\n")
    with open(os.path.join(out_dir, "gen_counts.h"), "w", encoding="utf-8") as header:
        header.write("/* Made by gen_script.py: how many entries gen_texts.h has. */\n"
                     f"enum {{ TALKS_1 = {len(first)}, TALKS_2 = {len(second)}, LINES_2 = {len(lines)}, RULES = {len(rules)} }};\n"
                     + "".join(f'#define GEN_SCRIPT_IMPORTED_{i} {int(receipt["games"][str(i)]["mode"] == "verbatim")}\n'
                               f'#define GEN_SCRIPT_LABEL_{i} "{("Generations" if i == 1 else "GENERATIONS") if receipt["games"][str(i)]["mode"] == "verbatim" else ("    Adapted" if i == 1 else "ADAPTED")}"\n' for i in (1, 2)))
    if pack_path:
        with open(os.path.join(out_dir, "script-receipt.json"), "w", encoding="utf-8") as report:
            json.dump(receipt, report, indent=2)
    with open(os.path.join(out_dir, "gen_far.bin"), "wb") as store:             # for install.py: number, then length and bytes of each
        store.write(len(far).to_bytes(2, "little") + b"".join(len(data).to_bytes(2, "little") + data for data in far))
        store.write(b"".join(key.to_bytes(4, "little") + len(data).to_bytes(2, "little") + data for key, data in ((0, dictionary), *people.items()) if people))
    longest = max(len(page) for text in texts for page in text.split("\f"))
    print(f"people in the towns: {len(people)} texts, {sum(map(len, people.values()))} + {len(dictionary)} bytes")
    print(f"I: {len(first)}, II: {len(second)} and {len(lines)} lines; {sum(map(len, texts))} letters in {len(near)} + {sum(map(len, far))} + "
          f"{2 * len(pairs)} bytes; longest page {longest}, longest text {max(map(len, texts))}")
    return receipt


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pack", help="local script pack manifest")
    parser.add_argument("--out", help="output folder (required with --pack)")
    parser.add_argument("--template", action="store_true", help="print the complete route mapping template, then exit")
    args = parser.parse_args()
    if args.template:
        if args.pack or args.out:
            parser.error("--template must be used alone")
        print(json.dumps({"version": 1, "games": {str(game): {
            "source": f"generation{game}-export.json", "sha256": "REPLACE_WITH_SHA256",
            "mapping": {name: None for name, _, _ in read_script(f"generations_ps{game}.txt")}}
            for game in (1, 2)}}, indent=2))
        return
    if args.pack and not args.out:
        parser.error("--pack requires a separate output directory")
    generate(args.out or HERE, args.pack)


if __name__ == "__main__":
    main()
