"""Script: Generations with a pack: what the people in the towns say (tools/generation_people.py).

In the ROM: every text stands there as the pack has it.
I: gen_ps1.c runs on this computer; every answer of every person is heard when its conditions are given, line by line as the game would ask
   for it, and never one whose conditions are not given.  Then some people are asked in the running game.
II: every answer is heard in the running game."""
import json
import os
import re
import subprocess
import sys
import tempfile

import verify_generations                                  # it finds gen_script and script_pack
import gen_script
import install
import script_pack
from psc import console as consoles

PORTABLE = True
NOW = 0x0203DF00                               # variables of gen_ps2.c
HERE = os.path.dirname(os.path.abspath(__file__))
INGAME = os.path.join(HERE, "..", "source", "ingame")
SIGNS = {0x3F + number: sign for number, sign in enumerate(".:`',-!?()")}


def letters_1(codes):
    def letter(code):
        return " " if not code else chr(47 + code) if code < 11 else chr(54 + code) if code < 37 else chr(60 + code) if code < 63 else SIGNS[code]
    return "".join(map(letter, codes))


class Answer:
    """One of the things that somebody can say"""

    def __init__(self, game, words, by_id, where):
        self.when, self.text = words["when"], None
        self.given = dict(word.partition("=")[::2] for word in self.when.split())
        self.stages = [stage for part in self.given.get("stage", "0-13").split(",")
                       for stage in range(int(part.split("-")[0]), int(part.split("-")[-1]) + 1) if game == 1 or stage < 12]
        if words["turns"]:
            self.text = "\f".join(script_pack.people_pages(game, [(turn["speaker"], by_id[turn["id"]]) for turn in words["turns"]], where))

    def fits(self, stage, party, things):
        def number(field):
            return int(self.given[field], 16)
        return (stage in self.stages and ("has" not in self.given or number("has") in things) and ("no" not in self.given or number("no") not in things) and
                set(self.given.get("with", "").split(",")) - {""} <= party)


def load():
    with open(verify_generations.PACK, encoding="utf-8") as file:
        pack = json.load(file)
    result = {}
    for game in (1, 2):
        item = pack["games"][str(game)]
        with open(os.path.join(os.path.dirname(verify_generations.PACK), item["source"]), encoding="utf-8") as file:
            by_id = {entry["id"]: entry["text"] for entry in json.load(file)["entries"]}
        result[game] = {key: ([Answer(game, words, by_id, key) for words in entry["words"]], entry["question"]) for key, entry in item["people"].items()}
        texts = script_pack.people_texts(game, item["people"], by_id, f"PS{game}")
        result[game, "texts"] = {number | (0x8000 if game == 2 else 0): text for number, text in texts.items()}
    return result


def words_in_rom(rom, wanted, headers):
    """Reads the list and the texts as people_page() does."""
    with open(os.path.join(headers, "gen_texts.h"), encoding="utf-8") as file:
        count = int(re.search(r"gen_far\[(\d+)\] = \{ \d+ \}", file.read()).group(1)) - 1

    def word(at):
        return int.from_bytes(rom[at:at + 4], "little")

    def code(at, number):
        at += number // 2 * 3
        return rom[at + 1] >> 4 | rom[at + 2] << 4 if number & 1 else rom[at] | (rom[at + 1] & 15) << 8

    start, end = (address - 0x08000000 for address in install.GENERATIONS_ROOMS[".gen4"])
    for table in range(start, end - 4 * count, 4):
        if all(8 <= rom[table + 4 * i + 3] <= 9 for i in range(count + 1)):
            break
    here, found = word(table + 4 * count) - 0x08000000, {}
    pairs = word(here) - 0x08000000
    here += 4

    def letters(value):
        if value < 256:
            return chr(value)
        return letters(code(pairs, 2 * (value - 256))) + letters(code(pairs, 2 * (value - 256) + 1))
    while word(here) != 0xFFFF:
        at, number, text = word(here + 4) - 0x08000000, 0, ""
        while code(at, number):
            text += letters(code(at, number))
            number += 1
        found[word(here)] = text
        here += 8
    return [key for key in wanted if found.get(key) != wanted[key]] + [key for key in found if key not in wanted]


PROBE = r"""
#include <stdio.h>
#include "ps1.h"
#include "generations.h"
unsigned char gba[0x10000];
int main(void)
{
    int a, b;
    char what[8];
    while (scanf("%7s %x %x", what, &a, &b) == 3) {
        if (*what == 's') { Z8(a) = b; continue; }
        if (*what == 'o') { script_set(1, a); continue; }
        Z8(0xDEB5) = 0x8000 + 3 * a; Z8(0xDEB6) = (0x8000 + 3 * a) >> 8;
        gen1_text_begins();
        for (int n = 0; !Z8(0xDEB3) && n < 900; n++) {
            Z8(0xDFD2) = 0;
            gen1_next_letter();
            printf("%02x ", Z8(0xDEB4));
            if (Z8(0xDFD0) != 0xB0) printf("bad ");
            for (int i = 0; i < Z8(0xDFD2); i++) printf("%02x ", Z8(0xDFB0 + i));
        }
        printf("\n"); fflush(stdout);
    }
    return 0;
}
"""
MEMORY = """
#include <stdint.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int8_t s8; typedef int16_t s16; typedef int32_t s32;
extern unsigned char gba[0x10000];
#define R8(address) gba[(address) & 0xFFFF]
#define SAVE8(address) gba[0xF000 + ((address) & 0xFFF)]
#define MEM(address) (gba + ((address) & 0xFFFF))
"""


def moment_1(stage, party, things):
    """(address, value) for this part of the story; who = everybody who has joined by then"""
    joined = {0} | {1 + "MTL".index(who) for who in party}
    things = [*things]
    rows = [(0xC400 + 16 * who, int(who in joined)) for who in range(4)] + [(0xC405 + 16 * who, int(who in joined)) for who in range(4)]
    rows += [(0xC40A + 16 * who + place, 0) for who in range(4) for place in range(3)]
    rows += [(0xC516, int(stage == 13)), (0xC504, 7 if stage >= 6 else int(stage == 5)), (0xC4E2, len(things))]
    return rows + [(0xC4C0 + i, thing) for i, thing in enumerate(things)]


def stage_1(party, things, is_late, is_free, is_over):
    if is_over:
        return 13
    if is_late:
        return 6 + 2 * (0x1F in things) + sum(thing in things for thing in (0x18, 0x0F, 0x30, 0x3C))
    return 5 if is_free else 4 if "L" in party else 3 if 0x37 in things else 2 if "T" in party else 1 if "M" in party else 0


def check_1(report, people, headers):
    with tempfile.TemporaryDirectory() as folder:
        for name, text in (("probe.c", PROBE), ("gba_memory.h", MEMORY)):
            with open(os.path.join(folder, name), "w", encoding="utf-8") as file:
                file.write(text)
        program = os.path.join(folder, "probe")
        subprocess.run(["gcc", "-O1", "-w", "-fsanitize=address,undefined", "-DPORTABLE", "-DGENERATIONS", "-I" + folder, "-I" + INGAME, *script_pack.header_flags(headers),
                        os.path.join(folder, "probe.c"), os.path.join(INGAME, "generations.c"), os.path.join(INGAME, "gen_ps1.c"), "-o", program], check=True)
        game = subprocess.Popen([program], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

        def tell(line):
            game.stdin.write(line + "\n")

        def ask(number):
            tell(f"ask {number:x} 0")
            game.stdin.flush()
            return game.stdout.readline().split()

        heard, wrong = set(), []
        tell("on 0 0")
        report.equal(ask(8), [], "I, Original: nobody says anything else")
        tell("on 1 0")
        parties = [(), ("M",), ("M", "T"), ("M", "T", "L")]
        for key, (answers, is_question) in people.items():
            number = int(key, 16)
            for answer in answers:
                wanted = [int(answer.given[field], 16) for field in ("has",) if field in answer.given]
                for party in parties:
                    for late, free, over in ((0, 0, 0), (0, 1, 0), (1, 1, 0), (1, 1, 1)):
                        for more in ((), (0x37,), (0x33, 0x34), (0x0E, 0x0F, 0x17, 0x18, 0x1F, 0x21, 0x22, 0x23, 0x26, 0x2C, 0x2D, 0x30, 0x31, 0x32, 0x36, 0x3A, 0x3C)):
                            things = [*dict.fromkeys([*wanted, *more])]
                            things = things if answer.given.get("no") is None else [thing for thing in things if thing != int(answer.given["no"], 16)]
                            stage = stage_1(party, things, late, free, over)
                            if not answer.fits(stage, set(party), things) or (key, answer.when, answer.text) in heard:
                                continue
                            for address, value in moment_1(stage if stage in (5, 13) else 6 if late else 0, party, things):
                                tell(f"set {address:x} {value:x}")
                            tell("set debb 0")
                            tell("set debc 0")
                            right = [other for other in answers if other.fits(stage, set(party), things)]
                            for turn in range(len(right) + 1):
                                expected = right[turn % len(right)]
                                codes = [int(item, 16) for item in ask(number)]
                                if expected.text is None:
                                    said = None if not codes else "?"
                                else:
                                    pages, end = [[[]]], codes.pop() if codes else 0
                                    for item in codes:
                                        if item == 0x64:
                                            pages[-1].append([])
                                        elif item == 0x65:
                                            pages.append([[]])
                                        else:
                                            pages[-1][-1].append(item)
                                    said = "\f".join("\n".join(letters_1(line) for line in page) for page in pages)
                                    if end != (0x66 if is_question else 0x68):
                                        said += "?"
                                if said != (expected.text and expected.text.replace(";", ",")):
                                    wrong.append((key, stage, turn, expected.when, said and said[:60]))
                                heard.add((key, expected.when, expected.text))
        game.stdin.close()
        report.equal(game.wait(), 0, "I: no fault in memory")
        everything = {(key, answer.when, answer.text) for key, (answers, _) in people.items() for answer in answers}
        report.equal(wrong[:5], [], "I: everybody says what fits, one after the other")
        report.equal(sorted(everything - heard, key=str)[:5], [], "I: every answer can be heard")


def check_1_in_the_game(report, rom_path):
    """Some people in the running game: pages, the end of a talk, the next answer, and Original."""
    play = verify_generations.First(rom_path)
    game, console = play.game, play.console

    def ask(number, script):
        console.restore(play.start)
        play.script(script)
        play.put(0xC2DB, number)                          # the number of the person, and the part of the game that begins a talk
        play.put(0xC202, 12)
        console.run(330)

    for number, name in ((4, "bucks"), (3, "jim"), (7, "dos")):
        for script in (1, 0):
            ask(number, script)
            report.picture(console.screen(), f"people_1_{name}_{script}")
            for _ in range(5):
                if game.ram(0xC202) == b"\x09":
                    break
                console.press("A", 4, 200)
            report.check(game.ram(0xC202) in (b"\x09", b"\x0d", b"\x0c"), f"I, {name}: the game goes on")


def check_2(report, people, rom_path, picture=None):
    play = verify_generations.Second(rom_path)
    game, console = play.game, play.console
    wrong, heard = [], 0

    def moment(answer, stage, party, things, town):
        console.restore(play.start)
        play.script(1)
        for flag in play.ALL:
            game.set_ram(0xC700 + flag, (flag in play.FLAGS[stage],))
        game.set_ram(0xC7E0, bytes((0, 0, 0xFF, 0xFF, 7, 0, 3, 1, 4, 0, 0, 0, 0, 0, 0, 0)))
        game.set_ram(0xC7F0, b"\xA7" + b"\xff" * 7 + bytes(5) + b"\xff" * 3)
        game.set_ram16(0xC600, len(party) - 1)
        for place, who in enumerate(party):
            game.set_ram16(0xC608 + 2 * place, who)
            game.set_ram16(0xC002 + 64 * who, 50)
            game.set_ram(0xC027 + 64 * who, bytes(17))
        game.set_ram(0xC027, bytes((len(things), *things)))
        if town:
            game.set_ram16(0xC640, int(town, 16))

    def said(number, turn):
        """The answer after so many others (asked_again and last_words in struct Now, gen_ps2.c)."""
        console.write(NOW + 17, bytes((turn - 1 & 255, *number.to_bytes(2, "little"))))
        game.set_ram16(0xDE10, 0x1C)
        game.set_ram16(0xCD00, number)
        console.run(60)
        if console.read(NOW + 17, 1)[0] != turn:
            return "counted more than once"
        return " ".join(game.text().replace("|", " ").replace("\f", " ").split())

    for key, (answers, _) in people.items():
        number, _, town = key.partition("/")
        for index, answer in enumerate(answers):
            if answer.text is None:
                continue
            party, stage = [0, *map(int, filter(None, answer.given.get("with", "").split(",")))], answer.stages[0]
            things = [int(answer.given["has"], 16)] if "has" in answer.given else []
            right = [other for other in answers if other.fits(stage, set(map(str, party)), things)]
            moment(answer, stage, party, things, town)
            text = said(int(number, 16), right.index(answer))
            if text != " ".join(answer.text.split()):
                wrong.append((key, answer.when, text[:50], answer.text[:50]))
            heard += 1
            if picture:
                picture(key, index, console.screen())
    report.equal(wrong[:4], [], f"II: every answer ({heard}) is heard")


def run(report, rom_path):
    if not os.path.exists(verify_generations.PACK) or "verbatim" not in os.path.basename(rom_path):
        return
    everything = load()
    headers = verify_generations.header_dir(rom_path)
    with open(rom_path, "rb") as file:
        rom = file.read()
    report.equal(words_in_rom(rom, {**everything[1, "texts"], **everything[2, "texts"]}, headers), [], "the words in the ROM")
    check_1(report, everything[1], headers)
    check_1_in_the_game(report, rom_path)
    check_2(report, everything[2], rom_path)
