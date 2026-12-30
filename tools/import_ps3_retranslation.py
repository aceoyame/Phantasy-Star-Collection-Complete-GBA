#!/usr/bin/env python3
"""Makes source/ingame/ps3_improved.txt from the script of ExcalZ's Phantasy Star III retranslation.

    python3 tools/import_ps3_retranslation.py dialogue.json ORIGINAL.md ROM.gba

    dialogue.json   work/dialogue.json of https://github.com/ExcalZ/ps3-retranslation (MIT, see source/ingame/LICENSE-ps3-retranslation)
    ORIGINAL.md     the American cartridge of Phantasy Star III, to find out which text of the GBA version is which
    ROM.gba         a finished ROM

Only the words of the story are taken, no code.  That translation uses the Japanese names.  Here the people have the names of the
collection's option NAMES, and places, things and techniques the ones that stand in the menus of the game, so that both agree.
"""
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, "..", "source")
sys.path[:0] = [os.path.join(SOURCE, "portable"), SOURCE]
import ps3_texts                                           # noqa: E402

DOOR = 0x28734                                             # the game puts words of its own around this one (repairs/, TUNNELS)

# Names that the option changes: here -> the word in curly brackets, which ps3_improved.py knows
PEOPLE = {"Kein": "Rhys", "Marina": "Maia", "Searren": "Wren", "Lann": "Thea", "Lynn": "Sari", "Lein": "Nial", "Laia": "Laya",
          "Luise": "Alair", "Dan": "Ryan", "Shiin": "Sean", "Noin": "Crys", "Fuin": "Adan", "Luin": "Aron", "Luna": "Kara",
          "Laian": "Layan", "Laians": "Layans"}
# Everything else, longer names first
WORDS = [("Ain", "Ayn"), ("Riik", "Landen"), ("Flotraan", "Techna"), ("Grandirecta", "Divisia"), ("Pilotta", "Aerone"),
         ("Foundaury", "New Mota"), ("Crancrea", "Skyhaven"), ("Hyurri", "Ilan"), ("Lott", "Endora"), ("Quisto", "Quist"),
         ("the Dragon's Tail", "Cape Dragon Spine"), ("Dragon's Tail", "Dragon Spine"), ("the Isle of Sages", "Sage Isle"),
         ("Purple Moon satellite", "Dahlia"), ("the Purple Moon", "Dahlia"), ("Lune's Purple Moon", "Lune's moon Dahlia"),
         ("Satellite, the Blue Moon", "Azura"), ("the Blue Moon", "Azura"), ("Satellite, Azura", "Azura"),
         ("Azura Satellite", "Azura"), ("this Satellite place", "this Azura place"), ("this Satellite", "this satellite"),
         ("Satellite", "Azura"),
         ("Dark Falz", "Dark Force"), ("Neo Palma", "Neo Palm"), ("Palma", "Palm"), ("Algol", "Algo"),
         ("Exa Ocarina", "Escapipe"), ("Star Atomizer", "Star Mist"), ("Moon Atomizer", "Moon Dew"), ("Antipoison", "Antidote"),
         ("Megid", "Megido"), ("Foie", "Foi"), ("Gravt", "Gra"), ("Barta", "Tsu")]


# The ending goes on by the clock, not when a text is over, so these must not have more lines than the American ones: shortened here.
# (address in the original: text)
SHORTER = {
    0x303C0: 'MIEU "Look at the sky! {Sean}!" {LAYA} "A ship with the same shape as our own..." {WREN} "It is sending us a message."',
    0x3044E: 'MIEU "Look at the sky! {Crys}! We will collide with the sun!" {KARA} "Hey, you pilots! Change course, quickly!"',
    0x304DA: '{KARA} "They nearly roasted us alive..." {WREN} "A message from those pilots."',
    0x3052C: 'MIEU "Look at the sky! {Adan}!" {LAYA} "The pit of darkness is receding..." {KARA} "The people of Aerone did it!" {WREN} "A message is coming in."',
    0x305CE: 'MIEU "Look at the sky! {Aron}! A black hole..."',
    0x305FE: None,                                         # the American text
}


def adapt(text, original):
    """The words of the other translation with the names of this game."""
    # his daughter in one branch of the story has another name in the American version
    people = dict(PEOPLE)
    if "gwyn" in original.lower() and "laya" not in original.lower():
        people["Laia"] = "Gwyn"
    text = re.sub(r" +", " ", re.sub(r"\{(BR|PAGE)\}", " ", text)).strip()      # the lines are broken again when the text is shown
    for old, new in WORDS:
        text = re.sub(rf"\b{re.escape(old)}\b", new, text)
        if " " not in old and old != "Satellite":
            text = re.sub(rf"\b{re.escape(old.upper())}\b", new.upper(), text)
    for old, new in people.items():
        text = re.sub(rf"\b{old}\b", "{" + new + "}", text)
        text = re.sub(rf"\b{old.upper()}\b", "{" + new.upper() + "}", text)
    text = text.replace("REACH SATELLITE", "REACH AZURA").replace("the Dahlia", "Dahlia").replace("Azura, was destroyed", "Azura was destroyed")
    text = text.replace('my son." Azura', "my son. Azura")
    return text.replace("{III}", "III")


def main():
    dialogue, original, rom = sys.argv[1:4]
    with open(dialogue, encoding="utf-8") as file:
        entries = json.load(file)["entries"]
    with open(original, "rb") as file:
        image = file.read()
    with open(rom, "rb") as file:
        gba = ps3_texts.GbaStory(file.read())

    # where each text begins in the original, and in the GBA version.  Some have several beginnings, four bytes apart.
    places = {}
    for letters, _, copy in ps3_texts.pairs(gba, image):
        start = max(address for address, _ in ps3_texts.original_texts(image) if address < letters)
        for step in range(0, letters - start, 4):
            places[start + step] = copy - step
    lines, missing = [], []
    for entry in entries:
        address = int(entry["addr"], 16)
        if address == DOOR or entry["en"] == entry["us"] or not entry["en"]:
            continue
        if address not in places:
            missing.append(entry["id"])
            continue
        text = SHORTER.get(address, adapt(entry["en"], entry["us"] or ""))
        if text:
            lines.append(f"{places[address]:08X} {text}")
    print(len(lines), "texts; not in the GBA version:", missing)
    letters = {c for line in lines for c in line[9:]}
    print("letters:", "".join(sorted(letters)))
    with open(os.path.join(SOURCE, "ingame", "ps3_improved.txt"), "w", encoding="utf-8") as out:
        out.write(
            "# Phantasy Star III, SCRIPT: IMPROVED.  Made by tools/import_ps3_retranslation.py from the English retranslation by\n"
            "# Excalibur_Z, https://github.com/ExcalZ/ps3-retranslation, Copyright (c) 2026 Excalibur_Z, MIT license\n"
            "# (LICENSE-ps3-retranslation).  Changed here: people, places, things and techniques have the names of this collection, and\n"
            "# the lines are broken by the game.  {Name} follows the option NAMES; {NAME:00}, {NUM:00} are what the game puts in.\n"
            "# Address of the text in the GBA version, then the text.\n")
        out.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
