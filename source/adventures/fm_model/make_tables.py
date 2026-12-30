#!/usr/bin/env python3
"""Writes fm_model_tables.h: the sine, the volumes, and the waves of an operator that modulates itself.

    python3 make_tables.py
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))

import fm_tables                                          # noqa: E402  (the path has to be set first)


def rows(values):
    return ["    " + ", ".join(map(str, values[at:at + 16])) + "," for at in range(0, len(values), 16)]


def table(kind, name, size, values):
    return "\n".join([f"static const {kind} {name}{size} = {{", *rows(values), "};", ""])


waves = memoryview(fm_tables.feedback_waves()).cast("h").tolist()
text = "/* made by make_tables.py */\n#include <stdint.h>\n\n"
text += "/* one wave, 1024 steps, 8191 = 1 */\n"
text += table("int16_t", "ym_sine", "[1024]", [round(8191 * math.sin((2 * i + 1) * math.pi / 1024)) for i in range(1024)])
text += "\n/* 32767 * 2^(-i/64); the rest of a volume is a shift */\n"
text += table("uint16_t", "ym_gain", "[64]", fm_tables.gain_mantissas())
text += "\n/* what comes out of an operator that modulates itself, see fm_tables.py */\n#define FEEDBACK_WAVES 21\n"
text += "static const int16_t ym_feedback_wave[FEEDBACK_WAVES][512] = {\n"
for at in range(0, len(waves), 512):
    text += "    {\n" + "".join("    " + line + "\n" for line in rows(waves[at:at + 512])) + "    },\n"
text += "};\n"
with open(os.path.join(HERE, "fm_model_tables.h"), "w", encoding="ascii") as header:
    header.write(text)
