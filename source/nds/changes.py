#!/usr/bin/env python3
"""The changes to GBARunner3, without repeating any line of it: only line numbers and our own lines.

    changes.py make OLD NEW LIST > changes.txt      LIST: the changed files, one path in each line
    changes.py apply FOLDER < changes.txt

"= PATH" begins a file; "d N C" removes C lines from line N on; "a N C" puts the C lines that follow behind line N.  All numbers are those of the
version in "versions".
"""
import difflib
import os
import sys


def lines_of(path):
    if not os.path.exists(path):
        return []
    with open(path, encoding="utf-8", newline="") as file:
        return file.read().split("\n")


def make(old, new, names):
    for name in names:
        before, after = lines_of(os.path.join(old, name)), lines_of(os.path.join(new, name))
        print("=", name)
        for kind, a, b, c, d in difflib.SequenceMatcher(None, before, after, False).get_opcodes():
            if kind in ("delete", "replace"):
                print("d", a + 1, b - a)
            if kind in ("insert", "replace"):
                print("a", b, d - c)
                print("\n".join(after[c:d]))


def apply(folder, text):
    files, at = {}, 0
    while at < len(text) and text[at]:
        kind, rest = text[at].split(" ", 1)
        at += 1
        if kind == "=":
            commands = files.setdefault(rest, [])
            continue
        line, count = map(int, rest.split())
        commands.append((kind, line, text[at:at + count] if kind == "a" else count))
        at += count if kind == "a" else 0
    for name, commands in files.items():
        path = os.path.join(folder, name)
        result = lines_of(path)
        for kind, line, what in reversed(commands):         # from the end, so that the numbers stay right
            if kind == "a":
                result[line:line] = what
            else:
                del result[line - 1:line - 1 + what]
        with open(path, "w", encoding="utf-8", newline="") as file:
            file.write("\n".join(result))


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8", newline="")
    if sys.argv[1] == "make":
        make(sys.argv[2], sys.argv[3], open(sys.argv[4]).read().split())
    else:
        sys.stdin.reconfigure(encoding="utf-8", newline="")
        apply(sys.argv[2], sys.stdin.read().split("\n"))
