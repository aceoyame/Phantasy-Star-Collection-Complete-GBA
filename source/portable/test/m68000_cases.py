#!/usr/bin/env python3
"""Makes thousands of single instructions of the 68000, and pairs of an instruction and a jump or Scc that depends on it, and
translates them.  m68000_cases.c compares the result with a reference processor.

    python3 m68000_cases.py OUT_DIR SEED [COUNT]        writes cases.bin (an image) and cases.c
"""
import os
import random
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, "..", "m68000"), os.path.join(HERE, "..")]
import instructions as I                                  # noqa: E402
import translate as T                                     # noqa: E402

FIRST, STEP, IMAGE_SIZE = 0x20000, 32, 0x100000
LEFT_OUT = {"stop", "reset", "trap", "rte", "rtr", "move to usp", "move from usp", "move to sr"}


IN_THE_OPCODE = {"moveq", "addq", "subq", "asr", "asl", "lsr", "lsl", "roxr", "roxl", "ror", "rol", "swap", "ext"}


def make(ops, rng, address):
    """Words of a random instruction with one of these opcodes, and the instruction.  Every operand is a place in the RAM or in
    the image, at an even address."""
    op = rng.choice(ops)
    words = [op] + [rng.randrange(0x10000) for _ in range(5)]
    probe = I.decode(lambda i: words[i], address)
    at = 2 if probe.name.startswith("movem") or (probe.name in ("btst", "bchg", "bclr", "bset") and not op & 0x100) else 1
    for operand in (probe.source, probe.destination):
        if operand is None or (operand.mode == I.IMMEDIATE and (probe.name in IN_THE_OPCODE or at == 2)):
            continue
        if operand.mode == I.IMMEDIATE:
            at += 2 if operand.size == 4 else 1
        elif operand.mode in (I.OFFSET, I.PC_OFFSET):
            words[at] = rng.randrange(-0x2000, 0x2000) & 0xFFFE
            at += 1
        elif operand.mode in (I.INDEX, I.PC_INDEX):
            words[at] &= 0x78FE if operand.mode == I.PC_INDEX else 0xF8FE        # the program is far away from the RAM
            at += 1
        elif operand.mode == I.SHORT:
            words[at] = rng.randrange(0x9000, 0xF000) & 0xFFFE
            at += 1
        elif operand.mode == I.LONG:
            words[at:at + 2] = [0x00FF, rng.randrange(0x1000, 0xF000) & 0xFFFE]
            at += 2
    if probe.kind in (I.JUMP_IF, I.LOOP, I.CALL, I.JUMP) and probe.source is None or probe.kind == I.LOOP:
        if op & 0xFF == 0 or probe.kind == I.LOOP:
            words[1] &= 0xFFFE
        else:
            words[0] &= 0xFFFE
    instruction = I.decode(lambda i: words[i], address)
    return words[:instruction.length // 2], instruction


def all_kinds():
    """Opcodes, sorted by what they do: one list per name, size and addressing modes."""
    kinds = {}
    for op in range(0x10000):
        i = I.decode(lambda k, op=op: op if k == 0 else 0x0010, FIRST)
        if i.kind == I.UNKNOWN or i.name in LEFT_OUT or i.kind in (I.TRAP, I.STOP, I.SET_STATUS):
            continue
        modes = tuple(o.mode if o else None for o in (i.source, i.destination))
        kinds.setdefault((i.name, i.size, modes, bool(i.count)), []).append(op)
    return kinds


class Cases(T.Program):
    """A program that consists of cases: every one is a function of its own."""

    def prepare(self, cases):
        for address, length in cases:
            addresses = [address]
            while self.next(addresses[-1]) is not None and self.next(addresses[-1]) < address + length:
                addresses.append(self.next(addresses[-1]))
            self.blocks[address] = addresses
        self.targets = {start: [] for start in self.blocks}
        self.functions = [[start] for start in sorted(self.blocks)]
        self.function_of = {group[0]: number for number, group in enumerate(self.functions)}
        self.heads, self.entries, self.number = set(), set(self.blocks), dict.fromkeys(self.blocks, 0)
        self.find_conditions()
        self.needed = {address: self.instruction(address).sets for addresses in self.blocks.values() for address in addresses}
        for addresses in self.blocks.values():
            if len(addresses) > 1:                        # of a pair only the condition counts
                self.needed[addresses[0]] = 0 if addresses[1] in self.answer else self.instruction(addresses[0]).sets


def main():
    out, seed = sys.argv[1], int(sys.argv[2])
    count = int(sys.argv[3]) if len(sys.argv) > 3 else 12000
    rng = random.Random(seed)
    kinds = all_kinds()
    names = sorted(kinds, key=str)
    producers = [kind for kind in names if I.decode(lambda k, op=kinds[kind][0]: op if k == 0 else 0x10, FIRST).sets & I.NZVC
                 and I.decode(lambda k, op=kinds[kind][0]: op if k == 0 else 0x10, FIRST).kind == I.PLAIN and "bcd" not in kind[0] and "div" not in kind[0]]
    image = bytearray(rng.randrange(256) for _ in range(IMAGE_SIZE))
    cases, info = [], []
    for number in range(count):
        address = FIRST + STEP * number
        is_pair = number % 3 == 2
        while True:
            words, first = make(kinds[rng.choice(producers) if is_pair else names[number % len(names)]], rng, address)
            if first.target is None or first.target % STEP:                     # not into another case
                break
        used = [first]
        if is_pair:
            at, condition = address + 2 * len(words), rng.randrange(2, 16)
            if rng.random() < 0.6:
                more = [0x6000 | condition << 8, 0x110 - at % STEP]
            else:
                more = [0x50C0 | condition << 8 | rng.randrange(8)]
            used.append(I.decode(lambda i, more=more: more[i], at))
            words = words + more
        struct.pack_into(f">{len(words)}H", image, address, *words)
        index = 0
        for instruction in used:
            for operand in (instruction.source, instruction.destination):
                if operand is not None and operand.index:
                    index |= 1 << (int(operand.index[1]) + (8 if operand.index[0] == "A" else 0))
        cases.append((address, 2 * len(words)))
        info.append((address, len(used), index))
    program = Cases(bytes(image))
    program.blocks = {}
    program.prepare(cases)
    T.Writer(program, "cases", {}).write(os.path.join(out, "cases.c"))
    with open(os.path.join(out, "cases.bin"), "wb") as image_file:
        image_file.write(image)
    with open(os.path.join(out, "cases.h"), "w", encoding="ascii") as header:
        header.write("/* address, instructions, registers that serve as an index */\nstatic const struct { u32 address; int instructions; u32 index; "
                     "const char *text; } cases[] = {\n")
        for address, length, index in info:
            text = " | ".join(program.instruction(a).text for a in program.blocks[address])
            header.write(f'    {{ 0x{address:x}, {length}, 0x{index:x}, "{text}" }},\n')
        header.write("};\n")
    print(f"{len(cases)} cases, {len(names)} kinds of instructions")


if __name__ == "__main__":
    main()
