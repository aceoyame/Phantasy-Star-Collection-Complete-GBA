"""Strict import of locally supplied dialogue exports. No download or translation."""
import hashlib
import json
import pathlib
import re
import textwrap

MAGIC = b"PSCPACK\0"
VERSION = 1
PARTY_2 = ("Eusis", "Nei", "Rudger", "Anne", "Huey", "Amia", "Keinz", "Silka")
GLYPHS = {1: re.compile(r"""[A-Za-z0-9 .,;:!'"?\-]+\Z"""),
          2: re.compile(r"""[A-Za-z0-9 .,;:"'!?\-]+\Z""")}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def unique(pairs):
    obj = {}
    for key, value in pairs:
        if key in obj:
            raise ValueError(f"duplicate JSON key: {key}")
        obj[key] = value
    return obj


def parse(data):
    return json.loads(data.decode("utf-8"), object_pairs_hook=unique)


def check_keys(obj, required, optional=()):
    if not isinstance(obj, dict) or not set(required) <= obj.keys() or obj.keys() - set(required) - set(optional):
        raise ValueError(f"expected keys {required}, optional {optional}")


def normalized(text, game, where):
    if not isinstance(text, str):
        raise ValueError(f"{where}: text must be a string")
    if any(ord(c) < 32 and c not in "\r\n\t" for c in text):
        raise ValueError(f"{where}: unsupported control character")
    result = " ".join(text.split())
    if not GLYPHS[game].fullmatch(result):
        raise ValueError(f"{where}: empty text or unsupported glyph; supply a compatible font, do not silently rewrite")
    return result


def wrap(text, width):
    """Lines of at most this width.  A word that is longer than a line goes on in the next one behind three dots or a hyphen."""
    words = []
    for word in text.split(" "):
        while len(word) > width:
            cut = max((word.rfind(mark, 0, width) + len(mark) for mark in ("...", "-", "?", "!", ",") if mark in word[:width]), default=0)
            if not 0 < cut < len(word):
                break
            words.append(word[:cut])
            word = word[cut:]
        words.append(word)
    return textwrap.wrap(" ".join(words), width, break_long_words=False, break_on_hyphens=False)


def render(text, game, speaker, where, is_line=False):
    """Only whitespace changes; speaker attribution is explicit, outside dialogue."""
    text = normalized(text, game, where)
    if is_line and ":" in text:
        raise ValueError(f"{where}: the PS2 original text renderer cannot display colons")
    width, height = (18, 6) if game == 1 else (24, 3 if is_line else 4)
    lines = wrap(text, width)
    if any(len(line) > width for line in lines):
        raise ValueError(f"{where}: a word exceeds {width} columns; needs renderer support")
    if game == 1:
        if not isinstance(speaker, str) or not GLYPHS[1].fullmatch(speaker) or len(speaker) > 18:
            raise ValueError(f"{where}: PS1 speaker label must be 1..18 supported characters")
        prefix = speaker + "\n"
    elif is_line:
        if speaker is not None:
            raise ValueError(f"{where}: replacement line must use null speaker")
        prefix = ""
    elif isinstance(speaker, str):                        # somebody without a portrait in the game: the name stands above the words
        if not GLYPHS[2].fullmatch(speaker) or len(speaker) > 22 or ":" in speaker:
            raise ValueError(f"{where}: a PS2 name must be 1..22 supported characters")
        prefix, height = "-" + speaker + ":\n", height - 1
    else:
        if speaker is not None and (type(speaker) is not int or speaker not in (*range(8), 23)):
            raise ValueError(f"{where}: PS2 portrait must be null, 0..7, 23 or a name")
        prefix = "-" if speaker is None else chr(64 + speaker)
    pages = [prefix + "\n".join(lines[i:i+height]) for i in range(0, len(lines), height)]
    if "".join(line for page in pages for line in page[len(prefix):].split()) != text.replace(" ", ""):
        raise ValueError(f"{where}: dialogue roundtrip mismatch")
    return pages


# ---- the people in the towns ----

IF_LETTERS = {"with": "W", "has": "N", "no": "A", "town": "T", "flag": "F"}      # enum WordsIf in generations.h


def people_condition(game, when, where):
    """The condition as it stands in the text: S and four digits for the parts of the story, a letter and two digits for all others."""
    out = ""
    for word in when.split():
        field, _, value = word.partition("=")
        if field == "stage" and re.fullmatch(r"[0-9]+(-[0-9]+)?(,[0-9]+(-[0-9]+)?)*", value):
            bits = 0
            for part in value.split(","):
                first, _, last = part.partition("-")
                if not 0 <= int(first) <= int(last or first) <= 15:
                    raise ValueError(f"{where}: {word}")
                bits |= sum(1 << stage for stage in range(int(first), int(last or first) + 1))
            out += f"S{bits:04X}"
        elif word == "gone" and game == 2:
            out += "G00"
        elif field == "with" and re.fullmatch(r"[MTL](,[MTL])*" if game == 1 else r"[0-7](,[0-7])*", value):
            out += f"W{sum(1 << ('AMTL'.index(who) if game == 1 else int(who)) for who in value.split(',')):02X}"
        elif field in ("has", "no", "town", "flag") and re.fullmatch(r"[0-9A-Fa-f]{1,2}", value):
            out += f"{IF_LETTERS[field]}{int(value, 16):02X}"
        else:
            raise ValueError(f"{where}: {word}")
    return out


def people_pages(game, turns, where):
    """What somebody in a town says, in the window of the game itself.  Who else speaks is named in front of his words; he who was
    asked is not, as in the game."""
    width, height = (29, 4) if game == 1 else (24, 3)
    pages = []
    for number, (speaker, text) in enumerate(turns):
        text = normalized(text.replace("*", "-").replace("\u00e9", "e"), game, where)      # neither game has these two
        name, room = "", height
        if len({speaker for speaker, _ in turns}) > 1 and (number or speaker in PARTY[game]):
            if game == 1:
                text = f"{speaker}: {text}"
            else:                                         # II has no colon: the name stands in a line of its own
                name, room = f"-{speaker}-\n", height - 1
        if game == 1:                                     # the game's quotation marks are different at the beginning and at the end
            text = re.sub(r'(^|[ (])"', r"\1`", text).replace('"', "'")
        elif ":" in text:
            raise ValueError(f"{where}: the game has no colon")
        lines = wrap(text, width)
        if any(len(line) > width for line in lines):
            raise ValueError(f"{where}: a word exceeds {width} columns")
        pages += [name + "\n".join(lines[at:at + room]) for at in range(0, len(lines), room)]
    return pages


PARTY = {1: {"Alisa", "Myau", "Tyrone", "Lutz"}, 2: set(PARTY_2)}


def people_texts(game, entries, by_id, where):
    """{number of the text: the packed list and all pages}, see generations.c"""
    out = {}
    for key, entry in entries.items():
        check_keys(entry, ("words",), ("question",))
        text_number, _, town = key.partition("/")
        number, rows, pages = int(text_number, 16) | int(town or "0", 16) << 16, [], []
        for words in entry["words"]:
            check_keys(words, ("when", "turns"))
            condition = people_condition(game, words["when"], f"{where}/{key}")
            new = []
            if words["turns"] is not None:
                for turn in words["turns"]:
                    check_keys(turn, ("id", "speaker"))
                new = people_pages(game, [(turn["speaker"], by_id[turn["id"]]) for turn in words["turns"]], f"{where}/{key}")
                if game == 2 and len("\f".join(new)) > 500:
                    raise ValueError(f"{where}/{key}: more than 500 letters")
            if new and new in [known for _, known in rows]:
                first = pages.index(new[0])
            else:
                first = len(pages)
                pages += new
            rows.append((f"{chr(0x31 + first)}{chr(0x30 + len(new))}{condition};", new))
        head = ("?" if entry.get("question") else ".") + "".join(row for row, _ in rows)
        if len(head) >= 136 or len(rows) > 12 or len(pages) > 70 or any(len(page) >= 136 for page in pages):
            raise ValueError(f"{where}/{key}: too much for one person")
        out[number] = "\f".join([head, *pages])
    return out


def reward_page(game, rule, names):
    """What the player reads after a talk that gives something.  This is a message of ours, not dialogue."""
    values = dict(word.split("=", 1) for word in rule.split() if "=" in word)
    things = []
    if "gives" in values:
        number = int(values["gives"], 16 if game == 1 else 10)
        if number not in names[game]:
            raise ValueError(f"PS{game}: no name for thing {number}")
        things.append(names[game][number])
    if "pays" in values:
        things.append(values["pays"] + " Meseta")
    if not things:
        return []
    return [("Received\n" if game == 1 else "-Received:\n") + "\n".join(things)]


def load(path, routes, names=None):
    """Every existing destination needs a mapping or explicit null. Reject ambiguity."""
    path = pathlib.Path(path).resolve()
    manifest = parse(path.read_bytes())
    check_keys(manifest, ("version", "games"))
    if type(manifest["version"]) is not int or manifest["version"] != VERSION or not isinstance(manifest["games"], dict):
        raise ValueError("unsupported script pack format")
    if not manifest["games"] or set(manifest["games"]) - {"1", "2"}:
        raise ValueError("pack games must contain PS1 and/or PS2")
    replacements, report, people = {}, {}, {}
    for key, item in manifest["games"].items():
        game = int(key)
        check_keys(item, ("source", "sha256", "mapping"), ("conditions", "people"))
        source = path.parent / item["source"]
        data = source.read_bytes()
        if sha(data) != item["sha256"]:
            raise ValueError(f"PS{game}: supplied export SHA-256 mismatch")
        exported = parse(data)
        check_keys(exported, ("edition", "entries"))
        if not isinstance(exported["edition"], str) or not exported["edition"].strip() or not isinstance(exported["entries"], list):
            raise ValueError(f"PS{game}: invalid export edition or entries")
        by_id = {}
        for entry in exported["entries"]:
            check_keys(entry, ("id", "text"))
            id = entry["id"]
            if not isinstance(id, str) or not id or id in by_id or not isinstance(entry["text"], str):
                raise ValueError(f"PS{game}: invalid or duplicate entry ID")
            by_id[id] = entry["text"]
        mapping = item["mapping"]
        if not isinstance(mapping, dict) or set(mapping) != set(routes[game]):
            raise ValueError(f"PS{game}: mapping must explicitly cover every existing destination; missing={sorted(set(routes[game])-set(mapping))}, extra={sorted(set(mapping)-set(routes[game]))}")
        conditions = item.get("conditions", {})
        if not isinstance(conditions, dict) or ("conditions" in item and set(conditions) != {k for k,v in mapping.items() if v is not None}):
            raise ValueError("trigger declarations must match imported routes")
        if any(not isinstance(rule, str) or not rule.strip() for rule in conditions.values()):
            raise ValueError("trigger must be nonempty text")
        used, omissions, imported = set(), [], {}
        for name, turns in mapping.items():
            if turns is None:
                omissions.append(name)
                replacements[game, name] = None
                continue
            if not isinstance(turns, list) or not turns:
                raise ValueError(f"{name}: expected turns or explicit null")
            pages, ids = [], []
            is_line = game == 2 and name.startswith("TEXT ")
            for turn in turns:
                check_keys(turn, ("id", "speaker"))
                id = turn["id"]
                if not isinstance(id, str) or id not in by_id:
                    raise ValueError(f"{name}: unknown source ID")
                pages.extend(render(by_id[id], game, turn["speaker"], f"PS{game}/{name}/{id}", is_line))
                ids.append({"id": id, "speaker": turn["speaker"], "text_sha256": sha(by_id[id].encode("utf-8"))})
                used.add(id)
            if not is_line:
                pages.extend(reward_page(game, conditions.get(name, ""), names))
            value = "\f".join(pages)
            if len(pages) > 255 or any(len(p) >= 136 for p in pages) or (is_line and len(value) > 500):
                raise ValueError(f"{name}: exceeds verified game window/buffer capacity")
            replacements[game, name] = value
            imported[name] = ids
        if not imported:
            raise ValueError(f"PS{game}: no imported routes; omit that game from the pack")
        people[game] = people_texts(game, item.get("people", {}), by_id, f"PS{game}")
        for entry in item.get("people", {}).values():
            used.update(turn["id"] for words in entry["words"] for turn in words["turns"] or ())
        report[key] = {"people": len(people[game]), "mode": "verbatim", "conditions": conditions, "edition": exported["edition"], "export_sha256": sha(data),
                       "mapped_routes": len(imported), "total_routes": len(mapping), "omitted_routes": sorted(omissions),
                       "unused_export_ids": sorted(set(by_id)-used), "routes": imported}
    return replacements, report, people


def header_flags(folder):
    if folder is None:
        return []
    folder = pathlib.Path(folder).resolve()
    return ['-DPSC_GEN_COUNTS="' + (folder / "gen_counts.h").as_posix() + '"',
            '-DPSC_GEN_TEXTS="' + (folder / "gen_texts.h").as_posix() + '"']
