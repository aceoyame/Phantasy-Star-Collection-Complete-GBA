#!/usr/bin/env python3
"""Turns nei_script.txt, the text of Nei's story, into nei_text.h.

    python3 gen_text.py            (run it after every change of nei_script.txt)

The script breaks the lines, and stops if a page has more than four of them.  In the text {H} is the hero, {2} to {7} are
Rudo, Amy, Hugh, Anna, Kain and Shir, {C} and {D} the two companions of the hero.
"""
import os
import re
import textwrap

HERE = os.path.dirname(os.path.abspath(__file__))
LINE_LENGTH, PAGE_LINES = 24, 4
NAME_CODES = {"H": 0x10, "C": 0x0E, "D": 0x0F}            # see expand_letter() in scene.c; {2} is code 2 and so on
NAME_LENGTH = 4                                           # a name can have up to four letters

TALKS = ("PASEO", "MOTA", "ARIMA", "SHURE", "OPUTA", "NIDO TOWER", "ZEMA", "KUERI", "PIATA", "BIO LAB", "RORON",
         "UZO ISLAND", "CLIMATROL", "RUDO", "AMY", "HUGH", "ANNA", "KAIN", "SHIR")

# While lines are broken, a name stands in the text as one private letter and invisible ones up to its full length.
PRIVATE, FILLER = 0xE000, "\u2060"


def read_script(path):
    """[NAME] begins a text, an empty line begins a page."""
    texts, pages = {}, None
    with open(path, encoding="utf-8") as script:
        for line in script.read().split("\n"):
            heading = re.match(r"\[(.+)\]$", line)
            if line.startswith("#"):
                continue
            if heading:
                pages = texts[heading.group(1)] = [""]
            elif pages is None:
                continue
            elif not line.strip():
                if pages[-1]:
                    pages.append("")
            else:
                pages[-1] += (" " if pages[-1] else "") + line.strip()
    return {name: [page for page in pages if page] for name, pages in texts.items()}


def break_page(page):
    def name_letter(match):
        name = match.group(1)
        code = NAME_CODES[name] if name in NAME_CODES else int(name)
        return chr(PRIVATE + code) + FILLER * (NAME_LENGTH - 1)

    lines = textwrap.wrap(re.sub(r"\{(.)\}", name_letter, page), LINE_LENGTH, break_on_hyphens=False)
    assert len(lines) <= PAGE_LINES, f"this page has too many lines: {page}"
    assert all(len(line) <= LINE_LENGTH for line in lines), f"a word is too long: {page}"
    return "\n".join(lines).replace(FILLER, "")


def c_string(text):
    escapes = {"\n": "\\n", "\f": "\\f", '"': '\\"', "\\": "\\\\"}
    return "".join("\\%03o" % (ord(c) - PRIVATE) if ord(c) >= PRIVATE else escapes.get(c, c) for c in text)


def c_pages(pages, indent):
    """One C string per page, each in a line of its own."""
    strings = [c_string(break_page(page)) for page in pages]
    return ("\n" + indent).join(f'"{text}{"" if i == len(strings) - 1 else chr(92) + "f"}"'
                                for i, text in enumerate(strings))


def main():
    texts = read_script(os.path.join(HERE, "nei_script.txt"))
    out = ["/* Made by gen_text.py from nei_script.txt: change the text there. */", "",
           "struct Talk {", "    const char *name;", "    const char *text;", "};", "",
           f"static const struct Talk talks[{len(TALKS)}] = {{"]
    for name in TALKS:
        out += [f'    {{ "{name}",', f"      {c_pages(texts[name], '      ')} }},"]
    out += ["};"]
    for name, pages in texts.items():
        if name not in TALKS:
            out += ["", f"static const char TEXT_{name}[] =", f"    {c_pages(pages, '    ')};"]
    with open(os.path.join(HERE, "nei_text.h"), "w", encoding="utf-8") as header:
        header.write("\n".join(out) + "\n")
    print(len(texts), "texts,", sum(len(page) for pages in texts.values() for page in pages), "letters")


if __name__ == "__main__":
    main()
