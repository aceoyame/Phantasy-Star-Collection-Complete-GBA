#!/usr/bin/env python3
"""Puts pictures side by side for a quick look:  python3 sheet.py OUT.png COLUMNS picture.png ..."""
import sys

from PIL import Image


def main():
    out, columns, names = sys.argv[1], int(sys.argv[2]), sys.argv[3:]
    pictures = [Image.open(name).convert("RGB") for name in names]
    width, height = max(p.width for p in pictures), max(p.height for p in pictures)
    sheet = Image.new("RGB", (width * columns, height * ((len(pictures) + columns - 1) // columns)))
    for i, picture in enumerate(pictures):
        sheet.paste(picture, (width * (i % columns), height * (i // columns)))
    sheet.save(out)


if __name__ == "__main__":
    main()
