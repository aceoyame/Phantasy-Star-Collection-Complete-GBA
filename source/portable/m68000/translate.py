#!/usr/bin/env python3
"""Turns the 68000 program inside a Mega Drive cartridge image into C.

    python3 translate.py IMAGE OUT.c NAME [--places FILE] [--write-places FILE] [--names FILE] [--hooks FILE] [--ram START SIZE FROM]

    NAME            the C file defines "struct M68kProgram NAME_program" (m68k.h)
    --places        addresses that the program reaches although no jump names them, one hexadecimal number per line.
                    test/lockstep_md.c collects them while the program runs.
    --write-places  writes the ones of them that were really needed
    --names         names for addresses, one "address name" per line: functions, and variables in the work RAM
    --hooks         places in the program where it asks the machine around it, one address per line: HOOK in m68k.h
    --ram           a program that copies itself: SIZE bytes at FROM in the image run at START in the RAM (hexadecimal)

How it works

    1. find()       follows the program from the start, the interrupts and the places, through all jumps and calls
    2. split()      cuts it into blocks: an instruction that is jumped to begins one.  Blocks that jump to each other become one
                    C function.
    3. conditions   a jump that depends on a comparison before it becomes one line of C.  Flags are stored only where another part
                    of the program reads them; going backwards through the program shows where that is.
    4. write()      C, one line per instruction, with the original beside it

A function returns the address where the program goes on.  The time is asked at the head of every loop: if none is left, the
function returns the address of the loop, and the program goes on there later.  So interrupts come a few instructions later than
on the original, never in the middle of something.
"""
import argparse
import os
import struct
import sys

sys.path.insert(1, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from flow import c_table, connected, loop_heads, read_file
from instructions import (AFTER, ALL_FLAGS, BEFORE, CALL, CALL_COMPUTED, CALLS, JUMP, JUMP_COMPUTED, JUMP_IF, LOOP, NEVER_GOES_ON, PC_INDEX, PLAIN,
                          RETURN, RETURN_FROM_EXCEPTION, RETURN_WITH_FLAGS, SET_STATUS, STOP, TRAP, UNKNOWN, decode)
from write_c import FLAG_CONDITIONS, Instructions, changed_registers, exact_address, needs_of, opposite, store, value_of

VECTORS = [1, *range(2, 48)]           # numbers of the long words at the start of the image that are addresses of programs
BRA_W, BRA_S, JMP_L = 0x6000, 0x60, 0x4EF9


class Program:
    def __init__(self, image, ram=None):
        self.image = image + bytes(len(image) % 2)
        self.ram_start, self.ram_size, self.ram_from = ram or (0, 0, 0)
        self.words = struct.unpack(f">{len(self.image) // 2}H", self.image)
        self.instructions = {}         # address -> Instruction, for everything that was found
        self.starts = set()            # where a block begins
        self.called = set()
        self.return_sites = set()      # behind a call
        self.resumed = set()           # behind an instruction that may bring an interrupt
        self.unnamed = set()           # reached only through computed jumps
        self.hooks = set()             # before these instructions the machine around may do something
        self._visited = set()

    def is_in_ram(self, address):
        return self.ram_start <= address < self.ram_start + self.ram_size

    def is_inside(self, address):
        return (0 <= address < len(self.image) or self.is_in_ram(address)) and address % 2 == 0

    def word(self, address):
        if not self.is_inside(address):
            return 0
        return self.words[(address - self.ram_start + self.ram_from if self.is_in_ram(address) else address) // 2]

    def instruction(self, address):
        if address not in self.instructions:
            self.instructions[address] = decode(lambda i: self.word(address + 2 * i), address)
        return self.instructions[address]

    def next(self, address):
        """The address behind the instruction, or None if the program never goes on there."""
        instruction = self.instruction(address)
        following = address + instruction.length
        return following if instruction.kind not in NEVER_GOES_ON and self.is_inside(following) else None

    # ---- 1. finding the program ----

    def find(self, addresses):
        waiting = [address for address in addresses if address not in self.starts]
        self.starts.update(waiting)
        while waiting:
            address = waiting.pop()
            while address is not None and address not in self._visited:
                self._visited.add(address)
                instruction = self.instruction(address)
                following, found = self.next(address), []
                if instruction.target is not None and self.is_inside(instruction.target):
                    found.append(instruction.target)
                    if instruction.kind == CALL:
                        self.called.add(instruction.target)
                if instruction.kind in (JUMP_COMPUTED, CALL_COMPUTED):
                    table = self.jump_table(instruction)
                    self.unnamed |= set(table) - self.starts
                    found += table
                self.starts.update(found)
                waiting += [target for target in found if target not in self._visited]
                if following is not None:
                    if instruction.kind in CALLS:
                        self.return_sites.add(following)
                        self.starts.add(following)
                    if instruction.kind in (SET_STATUS, STOP, TRAP):
                        self.resumed.add(following)
                        self.starts.add(following)
                address = following

    def jump_table(self, instruction):
        """JMP or JSR into a list of BRA or JMP instructions: the program chooses one by a number."""
        if instruction.source.mode != PC_INDEX:
            return []
        places, address = [], instruction.source.value
        while self.is_inside(address):
            word = self.word(address)
            if word == BRA_W:
                length = 4
            elif word >> 8 == BRA_S and word & 0xFF:
                length = 2
            elif word == JMP_L:
                length = 6
            else:
                break
            places.append(address)
            address += length
        return places if len(places) > 1 else []

    def add_unnamed(self, addresses):
        """Adds addresses that somebody saw being reached, if the program does not name them itself.

        An address in the middle of code that was found already is left out: there the program went on after an interrupt.
        """
        again = True
        while again:
            again = False
            for address in sorted(set(addresses)):
                if self.is_inside(address) and address not in self._visited:
                    self.unnamed.add(address)
                    self.find([address])
                    again = True

    def add_hooks(self, addresses):
        for address in addresses:
            if address not in self._visited:
                sys.exit(f"a hook at {address:X}, where no instruction was found")
        self.hooks = set(addresses)
        self.starts |= self.hooks

    # ---- 2. blocks and functions ----

    def split(self):
        self.blocks = {}
        for start in sorted(self.starts & self._visited):
            addresses, address = [], start
            while True:
                addresses.append(address)
                address = self.next(address)
                if address is None or address in self.starts:
                    break
            self.blocks[start] = addresses
        self.targets = {}
        for start, addresses in self.blocks.items():
            targets = [self.instruction(address).target for address in addresses if self.instruction(address).kind in (JUMP, JUMP_IF, LOOP)]
            if self.next(addresses[-1]) in self.blocks:
                targets.append(self.next(addresses[-1]))
            self.targets[start] = [target for target in targets if target in self.blocks]
        self.functions = connected(self.blocks, self.targets)
        self.function_of = {start: number for number, group in enumerate(self.functions) for start in group}
        named = (self.unnamed | self.return_sites | self.resumed | self.called | self.hooks) & set(self.blocks)
        self.heads = loop_heads(self.functions, self.targets, named)
        self.entries = named | self.heads | {group[0] for group in self.functions}
        self.number = {}               # of an entry inside its function
        for group in self.functions:
            for number, start in enumerate(start for start in group if start in self.entries):
                self.number[start] = number

    # ---- 3. conditions and flags ----

    def find_conditions(self):
        """answer[address] = the instruction before it, in the same block, that says directly whether the condition is true.
        asked[address] = the conditions that others want from this instruction, and the last one that asks."""
        self.answer, self.asked = {}, {}
        for addresses in self.blocks.values():
            for position, address in enumerate(addresses):
                instruction = self.instruction(address)
                if not instruction.condition or not instruction.reads:
                    continue
                for before in reversed(addresses[:position]):
                    producer = self.instruction(before)
                    if producer.sets & instruction.reads:
                        if instruction.condition in needs_of(producer) and not instruction.reads & ~producer.sets:
                            self.answer[address] = before
                            conditions, _ = self.asked.setdefault(before, ([], None))
                            self.asked[before] = conditions + [instruction.condition], address
                        break

    def find_flags(self):
        """needed[address] = the flags of this instruction that have to be stored, because somebody reads them.

        A function that returns has to deliver what is wanted at any return site, not only at those of its known callers:
        nobody can say which functions are also called through computed jumps.
        """
        wanted, self.needed = dict.fromkeys(self._visited, 0), {}         # wanted: before the instruction
        changed = True
        while changed:
            changed, anywhere = False, 0
            for address in (self.return_sites | self.unnamed | self.called) & self._visited:
                anywhere |= wanted[address]
            for addresses in self.blocks.values():
                for address in reversed(addresses):
                    instruction, kind = self.instruction(address), self.instruction(address).kind
                    flags = 0
                    if kind in (RETURN, JUMP_COMPUTED, CALL_COMPUTED):
                        flags = anywhere
                    elif kind not in (RETURN_FROM_EXCEPTION, RETURN_WITH_FLAGS, UNKNOWN):
                        if kind in (JUMP, JUMP_IF, LOOP, CALL):
                            flags |= wanted.get(instruction.target, anywhere)
                        if kind not in (JUMP, CALL):
                            flags |= wanted.get(self.next(address), 0)
                    self.needed[address] = flags & instruction.sets
                    reads = 0 if address in self.answer else instruction.reads
                    flags = flags & ~instruction.sets | reads
                    if wanted[address] != flags:
                        wanted[address] = flags
                        changed = True


class Writer:
    """4. C.  The words in capitals are explained in m68k.h."""

    def __init__(self, program, name, names):
        self.p = program
        self.name = name
        self.names = names
        self.lines = []

    def write(self, path):
        p = self.p
        self.lines = ["/* made by translate.py - do not edit */", '#include "m68k.h"', ""]
        self.lines += [f"static u32 {self.function_name(number)}(u32 number);" for number in range(len(p.functions))]
        for number in range(len(p.functions)):
            self.function(number)
        self.tables()
        with open(path, "w", encoding="ascii") as c_file:
            c_file.write("\n".join(self.lines) + "\n")

    def function_name(self, number):
        first = self.p.functions[number][0]
        return self.names.get(first, "f") + f"_{first:06X}"

    @staticmethod
    def label(address):
        return f"L_{address:06X}"

    def function(self, number):
        p, group = self.p, self.p.functions[number]
        self.current = number
        entries = [start for start in group if start in p.entries]
        self.lines += ["", f"static u32 {self.function_name(number)}(u32 number)", "{"]
        if len(entries) > 1:
            self.lines.append("    switch (number) {")
            self.lines += [f"    case {p.number[start]}: goto {self.label(start)};" for start in entries]
            self.lines += ["    default: NEVER;", "    }"]
        elif entries[0] != group[0]:
            self.lines.append(f"    goto {self.label(entries[0])};")
        else:
            self.lines.append("    (void)number;")
        for position, start in enumerate(group):
            self.block(start, group[position + 1] if position + 1 < len(group) else None)
        self.lines.append("}")

    # ---- one block ----

    def block(self, start, written_next):
        """written_next: the block whose C comes behind this one."""
        p, addresses = self.p, self.p.blocks[start]
        self.lines.append(f"{self.label(start)}: {{")
        if start in p.heads:
            self.lines.append(f"    CHECK(0x{start:x});")
        if start in p.hooks:
            self.lines.append(f"    HOOK(0x{start:x});")
        self.writer, self.values, self.comments = Instructions(), {}, []
        begin = 0
        for position, address in enumerate(addresses):
            if position == begin:                         # the time of everything up to the next jump
                end = begin
                while end + 1 < len(addresses) and p.instruction(addresses[end]).kind == PLAIN:
                    end += 1
                part = [p.instruction(a) for a in addresses[begin:end + 1]]
                self.lines.append(f"    TIME({sum(i.cycles for i in part)}, {len(part)});")
                begin = end + 1
            self.instruction(address, addresses, position)
        following = p.next(addresses[-1])
        if following is not None and p.instruction(addresses[-1]).kind not in CALLS:
            self.go_on(following, written_next)
        self.lines.append("}")

    def go_on(self, address, written_next):
        if address != written_next:
            self.lines.append(f"    {self.jump(address)}")

    def line(self, statements, address):
        """Statements that belong to an instruction.  Without any, its text moves to the next line of C."""
        instruction = self.p.instruction(address)
        self.comments.append(f"{address:06X}  {instruction.text}")
        if not statements:
            return
        rows, row = [], ""
        for statement in statements:
            if row and len(row) + len(statement) > 90:
                rows.append(row)
                row = ""
            row += (" " if row else "") + statement
        rows.append(row)
        self.lines.append(f"    {rows[0]:<72}/* {' | '.join(self.comments)} */")
        self.lines += [f"    {row}" for row in rows[1:]]
        self.comments = []

    def condition(self, address, name):
        """A condition as C, from an instruction of this block or from the stored flags."""
        before = self.p.answer.get(address)
        return self.values[before].condition(name) if before is not None else FLAG_CONDITIONS[name]

    def jump(self, address):
        """To another block of this function, or out of it."""
        return f"goto {self.label(address)};" if self.p.function_of.get(address) == self.current else f"return 0x{address:x};"

    def instruction(self, address, addresses, position):
        p, instruction = self.p, self.p.instruction(address)
        kind, following = instruction.kind, p.next(address)
        if kind == PLAIN and instruction.condition:                              # Scc
            self.set_by_condition(address, instruction)
        elif kind == PLAIN:
            conditions, last = p.asked.get(address, ([], None))
            changed, only_use = set(), False
            if last is not None:
                last_position = addresses.index(last)
                only_use = len(conditions) == 1 and last_position == position + 1
                for between in addresses[position + 1:last_position]:
                    changed |= changed_registers(p.instruction(between))
            statements, self.values[address] = self.writer.write(instruction, conditions, p.needed[address], changed, only_use)
            self.line(statements or ([";"] if position == len(addresses) - 1 else []), address)
        elif kind == JUMP:
            is_ours = p.function_of.get(instruction.target) == self.current
            self.line([self.jump(instruction.target) if is_ours else f"return {self.computed(instruction)};"], address)
        elif kind == JUMP_IF:
            self.line([f"if ({self.condition(address, instruction.condition)})", self.jump(instruction.target)], address)
        elif kind == LOOP:
            counter = value_of(instruction.source)
            loop = f"if ({counter}-- != 0) {self.jump(instruction.target)}"
            if instruction.condition != "f":
                loop = f"if ({self.condition(address, opposite(instruction.condition))}) {{ {loop} }}"
            self.line([loop], address)
        elif kind == CALL:
            target = instruction.target
            if target in p.blocks:
                text = f"CALL({self.function_name(p.function_of[target])}, {p.number[target]}, 0x{following:x});"
            else:
                text = f"CALL_FAR({self.computed(instruction)}, 0x{following:x});"
            self.line([text, self.jump(following)], address)
        elif kind == CALL_COMPUTED:
            self.line([f"CALL_FAR({self.computed(instruction)}, 0x{following:x});", self.jump(following)], address)
        elif kind == JUMP_COMPUTED:
            self.line([f"return GO({self.computed(instruction)});"], address)
        elif kind == RETURN:
            self.line(["return POP_L();"], address)
        elif kind == RETURN_WITH_FLAGS:
            self.line(["SET_FLAGS(POP_W()); return POP_L();"], address)
        elif kind == RETURN_FROM_EXCEPTION:
            self.line(["return RETURN_FROM_EXCEPTION();"], address)
        elif kind == TRAP:
            self.line([f"return EXCEPTION({32 + instruction.count}, 0x{following:x});"], address)
        elif kind == STOP:
            self.line([f"SET_STATUS({value_of(instruction.source)}); WAIT_FOR_INTERRUPT(); return 0x{following:x};"], address)
        elif kind == SET_STATUS:
            self.line([self.status(instruction), f"if (INTERRUPT_WAITS()) return 0x{following:x};"], address)
        else:
            self.line([f"return UNKNOWN_INSTRUCTION(0x{address:x});"], address)

    @staticmethod
    def status(instruction):
        if instruction.name == "move to sr":
            source = instruction.source
            step = f" A{source.register} += 2;" if source.mode == AFTER else ""
            return f"SET_STATUS({value_of(source)});{step}"
        sign = {"ori": "|", "andi": "&", "eori": "^"}[instruction.name]
        return f"SET_STATUS(GET_STATUS() {sign} {value_of(instruction.source)});"

    @staticmethod
    def computed(instruction):
        """Where a jump or call goes that leaves the known program."""
        return exact_address(instruction.source) if instruction.source else f"0x{instruction.target:x}"

    def set_by_condition(self, address, instruction):
        destination, condition = instruction.destination, self.condition(address, instruction.condition)
        statements = []
        if instruction.reads == 0:
            text = store(destination, "0xff" if instruction.condition == "t" else "0")
        else:
            text = store(destination, f"{condition} ? 0xff : 0")
        if destination.mode == BEFORE:
            statements.append(f"A{destination.register} -= {destination.step};")
        statements.append(text)
        if destination.mode == AFTER:
            statements.append(f"A{destination.register} += {destination.step};")
        self.line(statements, address)

    def tables(self):
        """Where every entry is, sorted, so that the runtime finds an address by dividing the list in half."""
        p, entries = self.p, sorted(self.p.entries)
        names = ", ".join(self.function_name(number) for number in range(len(p.functions)))
        self.lines += ["", f"static M68kFunction *const functions[] = {{ {names} }};"]
        self.lines += c_table("u32 entry_address[]", [f"0x{address:06x}" for address in entries])
        self.lines += c_table("u16 entry_function[]", [str(p.function_of[address]) for address in entries])
        self.lines += c_table("u16 entry_number[]", [str(p.number[address]) for address in entries])
        self.lines += [f"const struct M68kProgram {self.name}_program = {{",
                       f"    functions, {len(entries)}, entry_address, entry_function, entry_number", "};"]


def read_numbers(path):
    with open(path, encoding="ascii") as text:
        return [int(line.split()[0], 16) for line in text if line.strip() and line[0] != "#"]


def read_names(path):
    with open(path, encoding="ascii") as text:
        return {int(line.split()[0], 16): line.split()[1] for line in text if line.strip() and line[0] != "#"}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("image")
    parser.add_argument("out")
    parser.add_argument("name")
    parser.add_argument("--places")
    parser.add_argument("--write-places")
    parser.add_argument("--names")
    parser.add_argument("--hooks")
    parser.add_argument("--ram", nargs=3)
    args = parser.parse_args()

    program = Program(read_file(args.image), [int(number, 16) for number in args.ram] if args.ram else None)
    vectors = {program.word(4 * number) << 16 | program.word(4 * number + 2) for number in VECTORS}
    program.find(sorted(address for address in vectors if program.is_inside(address) and address >= 0x100))
    if args.places:
        program.add_unnamed(read_numbers(args.places))
    if args.hooks:
        program.add_hooks(read_numbers(args.hooks))
    program.split()
    program.find_conditions()
    program.find_flags()
    Writer(program, args.name, read_names(args.names) if args.names else {}).write(args.out)
    if args.write_places:
        with open(args.write_places, "w", encoding="ascii") as places_file:
            places_file.writelines(f"{address:06x}\n" for address in sorted(program.unnamed))
    unknown = sum(program.instruction(address).kind == UNKNOWN for address in program.instructions)
    print(f"{len(program.functions)} functions, {len(program.blocks)} blocks, {sum(map(len, program.blocks.values()))} instructions, "
          f"{len(program.entries)} entries, {len(program.unnamed)} unnamed places, {unknown} unknown instructions")


if __name__ == "__main__":
    main()
