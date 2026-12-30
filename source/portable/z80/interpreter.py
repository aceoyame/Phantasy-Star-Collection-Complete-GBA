#!/usr/bin/env python3
"""Writes interpreter.inc: a function that runs one Z80 instruction, made from the table in instructions.py.

    python3 interpreter.py OUT
"""
import sys

import instructions as z80


def body(instruction, prefix_length):
    """The C code for one instruction.  Operands are in n8, n16 and d8."""
    kind = instruction.kind
    code = f"left -= {instruction.cycles}; REFRESH({instruction.refresh}); PC += {instruction.length}; "
    code += instruction.code.replace("{F}", "0xff")
    if instruction.length - prefix_length >= 3:
        target = "n16"
    else:
        target = "PC + (s8)n8"
    if kind == z80.DISABLE:
        code += "IFF1 = IFF2 = 0;"
    elif kind == z80.ENABLE:
        code += "IFF1 = IFF2 = 1; z80.just_enabled = 1;"
    elif kind == z80.HALT:
        code += "z80.halted = 1;"
    elif kind == z80.REPEAT:
        code += f" if ({instruction.condition}) {{ PC -= 2; left -= 5; }}"
    elif kind == z80.JUMP:
        code += f"PC = {target};"
    elif kind == z80.JUMP_IF:
        code += f" if ({instruction.condition}) {{ left -= {instruction.extra}; PC = {target}; }}"
    elif kind == z80.CALL:
        code += "PUSH(PC); PC = n16;"
    elif kind == z80.RESTART:
        code += f"PUSH(PC); PC = 0x{instruction.target:02x};"
    elif kind == z80.CALL_IF:
        code += f"if ({instruction.condition}) {{ left -= 7; PUSH(PC); PC = n16; }}"
    elif kind == z80.RETURN:
        code += "PC = POP();"
    elif kind == z80.RETURN_FROM_INTERRUPT:
        code += "RESTORE_INTERRUPTS(); PC = POP();"
    elif kind == z80.RETURN_IF:
        code += f"if ({instruction.condition}) {{ left -= 6; PC = POP(); }}"
    elif kind == z80.JUMP_TO_REGISTER:
        code += f"PC = {instruction.target};"
    return code


def operands(instruction, prefix_length):
    """Fetches the bytes behind the opcode."""
    at = prefix_length + 1
    if "d8" in instruction.code:
        return f"d8 = RD(PC + {at}); n8 = RD(PC + {at + 1}); "
    return f"n8 = RD(PC + {at}); n16 = RD16(PC + {at}); " if instruction.length > at else ""


def cases(prefix, indent):
    """One case per opcode behind these prefix bytes."""
    lines = []
    for opcode in range(256):
        if not prefix and opcode in (0xCB, 0xDD, 0xED, 0xFD) or prefix in ([0xDD], [0xFD]) and opcode in (0xCB, 0xDD, 0xED, 0xFD):
            continue
        code = prefix + [opcode] + [0] * 8
        instruction = z80.decode(lambda i: code[i], 0, operands_as_names=True)
        lines.append(f"{indent}case 0x{opcode:02x}: {operands(instruction, len(prefix))}{body(instruction, len(prefix))} break;")
    return lines


def main():
    lines = ["/* made by interpreter.py - do not edit */", "static void interpret_one(void)", "{",
             "    u32 op = RD(PC), n8 = 0, n16 = 0, d8 = 0, f = F;", "", "    (void)n8, (void)n16, (void)d8;", "    switch (op) {"]
    lines += cases([], "    ")
    for prefix in (0xCB, 0xED):
        lines += [f"    case 0x{prefix:02x}:", "        op = RD(PC + 1);", "        switch (op) {"]
        lines += cases([prefix], "        ") + ["        }", "        break;"]
    for prefix in (0xDD, 0xFD):
        lines += [f"    case 0x{prefix:02x}:", "        op = RD(PC + 1);", "        switch (op) {"]
        lines += cases([prefix], "        ")
        lines += ["        case 0xdd: case 0xfd: case 0xed:              /* the prefix does nothing */",
                  "            left -= 4; REFRESH(1); PC += 1; break;",
                  "        case 0xcb:", "            d8 = RD(PC + 2);", "            op = RD(PC + 3);", "            switch (op) {"]
        for opcode in range(256):
            code = [prefix, 0xCB, 0, opcode] + [0] * 4
            instruction = z80.decode(lambda i: code[i], 0, operands_as_names=True)
            lines.append(f"            case 0x{opcode:02x}: {body(instruction, 2)} break;")
        lines += ["            }", "            break;", "        }", "        break;"]
    lines += ["    }", "    F = f;", "}"]
    table = []
    for value in range(256):
        parity = bin(value).count("1") % 2 == 0
        table.append(value & (z80.SIGN | z80.FLAG_3 | z80.FLAG_5) | (0 if value else z80.ZERO) | (z80.PARITY if parity else 0))
    lines += ["", "const u8 parity_table[256] = {"]
    lines += ["    " + ", ".join(map(str, table[at:at + 16])) + "," for at in range(0, 256, 16)] + ["};"]
    with open(sys.argv[1], "w", encoding="ascii") as out:
        out.write("\n".join(lines) + "\n")


if __name__ == "__main__":
    main()
