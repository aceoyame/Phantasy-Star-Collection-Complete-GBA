#!/usr/bin/env python3
"""Turns the Z80 program inside a cartridge image into C.

    python3 translate.py IMAGE OUT.c NAME [--places FILE] [--write-places FILE] [--bank NUMBER FILE] [--machine FILE]

    NAME            the C file defines "struct Z80Program NAME_program" (z80.h)
    --places        addresses that the program reaches although no jump names them: jump tables, addresses put on the stack.
                    One "bank address" per line, hexadecimal.  test/lockstep.c collects them while the program runs.
    --write-places  writes the ones of them that were really needed
    --bank          a bank that is not in the image
    --machine       places where the machine has something better than the program: it does the whole loop that begins there.
                    One "bank address exit exit ..." per line; the exits are the addresses where the program can go on then.

How it works

    1. find()       follows the program from its start and the places, through all jumps and calls
    2. split()      cuts it into blocks: an instruction that is jumped to begins one, a jump ends one.  Blocks that jump to each
                    other become one C function.
    3. flags        most instructions set flags that nobody reads.  Going backwards through the blocks shows who needs what.
    4. time         the program must stop at the same instruction as on the original, when its time is over.  Asking before
                    every instruction would be slow, so a block asks once whether everything up to the next question fits.  If
                    not, it stops, and an interpreter does the rest of the time slice instruction by instruction.
    5. write()      C, one line per instruction, with the original beside it

A place in the program is a pair (bank, address).  Addresses below 4000h always belong to bank 0; the two other slots of 16 KB
show changing banks.  A function returns the place where the program goes on as one number: bank << 16 | address.
"""
import argparse
import os
import sys
from dataclasses import replace

sys.path.insert(1, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from flow import c_table, connected, loop_heads, read_file
from instructions import (ALL_FLAGS, CALL, CALL_IF, CALLS, DISABLE, ENABLE, HALT, JUMP, JUMP_IF, JUMP_TO_REGISTER, MACHINE, NEVER_GOES_ON,
                          PLAIN, READ_REFRESH, REPEAT, RESTART, RETURN, RETURN_FROM_INTERRUPT, RETURN_IF, decode)

BANK_SIZE = 0x4000
RAM = 0xC000
RESET, INTERRUPT, PAUSE_BUTTON = (0, 0x00), (0, 0x38), (0, 0x66)
LONGEST_WAY = 250                  # T states between two questions about the time; must fit into 8 bits
LONGEST_BLOCK = 40                 # instructions


def slot(address):
    return address // BANK_SIZE


def stands_alone(instruction):
    """These make a block of their own, because the machine may do more in their place than run one instruction."""
    return instruction.kind in (REPEAT, HALT, ENABLE, READ_REFRESH, MACHINE) or instruction.port


class Program:
    def __init__(self, image, more_banks=None, machine=()):
        self.image = image
        self.more_banks = more_banks or {}
        self.machine = {(bank, address): [(bank, way) for way in exits] for bank, address, *exits in machine}
        self.instructions = {}     # place -> Instruction, for everything that was found
        self.starts = set()        # places where a block begins
        self.called = set()
        self.return_sites = set()  # behind a call
        self.enabled = set()       # behind EI
        self.unnamed = set()       # reached only through computed jumps
        self._visited = set()

    def has_bank(self, bank):
        return bank < len(self.image) // BANK_SIZE or bank in self.more_banks

    def byte(self, bank, address):
        if bank in self.more_banks:
            return self.more_banks[bank][address % BANK_SIZE]
        return self.image[(bank * BANK_SIZE + address % BANK_SIZE) % len(self.image)]

    def destination(self, place, address):
        """The place that a jump reaches, or None if the bank there is only known while the program runs."""
        bank, here = place
        if address is None or address >= RAM:
            return None
        if slot(address) == 0:
            return 0, address
        return (bank, address) if slot(address) == slot(here) else None

    def next_place(self, place):
        bank, address = place
        return bank, (address + self.instruction(place).length) & 0xFFFF

    def goes_on_here(self, place):
        """The next instruction, unless it is in another slot."""
        following = self.next_place(place)
        return following if slot(following[1]) == slot(place[1]) else None

    def instruction(self, place):
        if place not in self.instructions:
            bank, address = place

            def byte(i):
                """An instruction can stand across two slots.  Then its end is in bank 1, which the game keeps in slot 1."""
                return self.byte(bank if slot(address + i) == slot(address) else 1, address + i)

            instruction = decode(byte, address)
            if place in self.machine:
                instruction = replace(instruction, kind=MACHINE, reads=ALL_FLAGS, sets=0, port=False, writes=None)
            self.instructions[place] = instruction
        return self.instructions[place]

    # ---- 1. finding the program ----

    def find(self, places):
        waiting = [place for place in places if place not in self.starts]
        self.starts.update(waiting)
        while waiting:
            place = waiting.pop()
            while place not in self._visited:
                self._visited.add(place)
                instruction, kind = self.instruction(place), self.instruction(place).kind
                following = self.goes_on_here(place)
                found = []
                if kind in (JUMP, JUMP_IF, *CALLS):
                    found.append(self.destination(place, instruction.target))
                    if kind in CALLS:
                        self.called.update(filter(None, found))
                        if following:
                            self.return_sites.add(following)
                found += self.machine.get(place, [])
                found = [target for target in found if target]
                self.starts.update(found)
                waiting += [target for target in found if target not in self._visited]
                if stands_alone(instruction):
                    self.starts.add(place)
                if kind == ENABLE:
                    self.enabled.add(self.next_place(place))
                if kind in NEVER_GOES_ON or self.changes_own_bank(place):
                    break
                if kind != PLAIN or instruction.port:
                    self.starts.add(self.next_place(place))      # behind it begins a new block, too
                if not following:
                    break
                place = following

    def changes_own_bank(self, place):
        """Does it write to the bank register of the slot in which it stands?  Then nobody knows what follows.

        Slot 0 does not count: it always shows bank 0 in these games, even if they write this number again.
        """
        instruction = self.instruction(place)
        if not isinstance(instruction.writes, int) or slot(place[1]) == 0:
            return False
        written = {instruction.writes, instruction.writes + 1} if "WR16" in instruction.code else {instruction.writes}
        return 0xFFFD + slot(place[1]) in written

    def add_unnamed(self, places):
        """Adds places that somebody saw being reached, if the program does not name them itself.

        A place in the middle of code that was found already is left out: there the program went on after an interrupt.
        """
        wanted = sorted({(bank, address) for bank, address in places if address < RAM and self.has_bank(bank)})
        again = True
        while again:
            again = False
            for place in wanted:
                if place not in self._visited:
                    self.unnamed.add(place)
                    self.find([place])
                    again = True

    # ---- 2. blocks and functions ----

    def split(self):
        while True:
            self.blocks, more = {}, set()
            for start in sorted(self.starts & self._visited):
                places, place = [], start
                while True:
                    places.append(place)
                    instruction, following = self.instruction(place), self.goes_on_here(place)
                    if (instruction.kind != PLAIN or instruction.port or not following or following in self.starts
                            or len(places) > LONGEST_BLOCK or self.changes_own_bank(place)):
                        if following not in self.starts and instruction.kind == PLAIN and following in self._visited:
                            more.add(following)
                        break
                    place = following
                self.blocks[start] = places
            if not more:
                break
            self.starts |= more
        self._find_successors()
        self._join_functions()

    def last(self, start):
        """The last instruction of a block and its place."""
        place = self.blocks[start][-1]
        return place, self.instruction(place)

    def _find_successors(self):
        """The blocks that may follow without a call or return, with the T states that a taken jump costs more."""
        self.successors = {}
        for start in self.blocks:
            place, instruction = self.last(start)
            ways = []
            if instruction.kind in (JUMP, JUMP_IF):
                ways.append((self.destination(place, instruction.target), instruction.extra if instruction.kind == JUMP_IF else 0))
            ways += [(way, 0) for way in self.machine.get(place, [])]
            if instruction.kind not in NEVER_GOES_ON and not self.changes_own_bank(place):
                ways.append((self.goes_on_here(place), 0))
            self.successors[start] = [(target, extra) for target, extra in ways if target in self.blocks]

    def _join_functions(self):
        self.functions = connected(self.blocks, self._targets())
        self.function_of = {start: number for number, group in enumerate(self.functions) for start in group}

    def find_circles(self):
        """Functions that call themselves, directly or through others."""
        calls = {number: set() for number in range(len(self.functions))}
        for start in self.blocks:
            place, instruction = self.last(start)
            if instruction.kind in CALLS:
                target = self.destination(place, instruction.target)
                if target in self.blocks:
                    calls[self.function_of[start]].add(self.function_of[target])
        self.reaches = {}
        for number in calls:                               # all functions that this one can get to
            seen, waiting = set(), [number]
            while waiting:
                for following in calls[waiting.pop()] - seen:
                    seen.add(following)
                    waiting.append(following)
            self.reaches[number] = seen

    def in_a_circle(self, start, target):
        """Whether a call from this block to that one may lead back to the function in which it stands."""
        function, called = self.function_of[start], self.function_of[target]
        return function == called or function in self.reaches[called]

    def _targets(self):
        return {start: [target for target, _ in ways] for start, ways in self.successors.items()}

    # ---- 3. flags ----

    def find_flags(self):
        """needed[block, place] = the flags of this instruction that somebody reads; wanted_after[block] = at its end.

        A function that returns has to deliver what is wanted at any return site, not only at those of its known callers:
        nobody can say which functions are also called through computed jumps.

        PUSH AF wants all flags, because some programs take them from the stack again as a number (Gaiden: 24EC, 2C16).
        """
        wanted = dict.fromkeys(self.blocks, 0)            # at the beginning of a block
        self.needed, self.wanted_after = {}, {}

        changed = True
        while changed:
            changed = False
            anywhere = 0
            for place in self.return_sites | self.unnamed:
                anywhere |= wanted.get(place, 0)
            for start, places in self.blocks.items():
                flags = self._wanted_after(start, wanted, anywhere)
                self.wanted_after[start] = flags
                for place in reversed(places):
                    instruction = self.instruction(place)
                    self.needed[start, place] = flags & instruction.sets
                    flags = flags & ~instruction.sets | instruction.reads
                if wanted[start] != flags:
                    wanted[start] = flags
                    changed = True

    def _wanted_after(self, start, wanted, anywhere):
        place, instruction = self.last(start)
        kind = instruction.kind
        if kind == RETURN_FROM_INTERRUPT or (kind == RETURN and start in self.enabled):
            return ALL_FLAGS                              # an interrupt ends, also with EI and RET: the program must not notice
        if kind not in NEVER_GOES_ON and (self.goes_on_here(place) not in self.blocks or self.changes_own_bank(place)):
            return ALL_FLAGS                              # on into another slot or bank
        flags = anywhere if kind in (RETURN, RETURN_IF, JUMP_TO_REGISTER) else 0
        for target, _ in self.successors[start]:
            flags |= wanted[target]
        if kind in (JUMP, JUMP_IF, *CALLS):
            flags |= wanted.get(self.destination(place, instruction.target), anywhere)
        return flags

    # ---- 4. time ----

    def place_checks(self):
        """checks[block] = the T states that must be left so that every instruction up to the next check begins in time."""
        checked = {place for place in self.unnamed | self.return_sites | self.called | {RESET, INTERRUPT, PAUSE_BUTTON}
                   if place in self.blocks}
        checked |= loop_heads(self.functions, self._targets(), checked)
        self.cycles = {start: sum(self.instruction(place).cycles for place in places) for start, places in self.blocks.items()}
        for start in self.blocks:                         # behind these nobody knows how much time is left
            place, instruction = self.last(start)
            if instruction.kind != ENABLE and stands_alone(instruction) and self.goes_on_here(place) in self.blocks:
                checked.add(self.goes_on_here(place))
            checked.update(way for way in self.machine.get(place, []) if way in self.blocks)
        reached, waiting = set(), list(checked)
        while waiting:                                    # a block that no checked one leads to needs its own check
            start = waiting.pop()
            if start not in reached:
                reached.add(start)
                waiting += [target for target, _ in self.successors[start]]
        checked |= set(self.blocks) - reached

        sys.setrecursionlimit(20000)
        while True:
            longest = {}

            def way(start):
                """(T states until the beginning of the last instruction before the next check, next block on that way)"""
                if start not in longest:
                    before_last = self.cycles[start] - self.last(start)[1].cycles
                    best = before_last, None
                    if self.last(start)[1].kind not in CALLS:
                        for target, extra in self.successors[start]:
                            if target not in checked:
                                length = self.cycles[start] + extra + way(target)[0]
                                if length > best[0]:
                                    best = length, target
                    longest[start] = best
                return longest[start]

            more = set()
            for start in checked:
                length, following = way(start)
                if length > LONGEST_WAY and following:    # one more check about half way
                    at, done = start, 0
                    while following and done + self.cycles[at] < length / 2:
                        done += self.cycles[at]
                        at, following = following, way(following)[1]
                    more.add(at if at != start else way(start)[1])
            more -= checked
            if not more:
                break
            checked |= more
        self.checks = {start: way(start)[0] for start in checked}

        # The checks are also the places where the program can go on after somebody else did a part: a computed jump, an
        # interrupt, the interpreter.  Each one has a number inside its function.
        self.number = {}
        for group in self.functions:
            for number, start in enumerate(start for start in group if start in checked):
                self.number[start] = number


class Writer:
    """5. C.  The words in capitals are explained in z80.h."""

    def __init__(self, program, name):
        self.p = program
        self.name = name
        self.lines = []

    def write(self, path):
        p = self.p
        self.lines = ["/* made by translate.py - do not edit */", '#include "z80.h"', ""]
        self.lines += [f"static u32 {self.function_name(number)}(u32 number);" for number in range(len(p.functions))]
        for number in range(len(p.functions)):
            self.function(number)
        self.tables()
        with open(path, "w", encoding="ascii") as c_file:
            c_file.write("\n".join(self.lines) + "\n")

    def function_name(self, number):
        bank, address = self.p.functions[number][0]
        return f"f_{bank:02X}_{address:04X}"

    @staticmethod
    def label(place):
        return f"L{place[0]:02X}_{place[1]:04X}"

    @staticmethod
    def far(place):
        """A place as one number.  The bank does not count in slot 0 and in RAM."""
        bank, address = place
        return f"0x{bank << 16 | address if BANK_SIZE <= address < RAM else address:x}"

    def function(self, number):
        p, group, name = self.p, self.p.functions[number], self.function_name(number)
        checks = sorted((start for start in group if start in p.checks), key=p.number.get)
        self.lines += ["", f"static const u16 at_{name[2:]}[] = {{ {', '.join(f'0x{address:04x}' for _, address in checks)} }};",
                       f"static u32 {name}(u32 number)", "{"]
        if len(checks) > 1:
            self.lines.append("    switch (number) {")
            self.lines += [f"    case {p.number[start]}: goto {self.label(start)};" for start in checks]
            self.lines += ["    default: NEVER;", "    }"]
        elif checks[0] != group[0]:
            self.lines.append(f"    goto {self.label(checks[0])};")
        for start in group:
            self.block(start)
        self.lines += ["stop:", f"    return STOPPED_AT(at_{name[2:]}[number], {group[0][0]});", "}"]

    # ---- where the program goes on ----

    def jump(self, place, address):
        target = self.p.destination(place, address)
        return f"goto {self.label(target)};" if target in self.p.blocks else f"return GO(0x{address:04x});"

    def go_on(self, place):
        following = self.p.next_place(place)
        if self.p.goes_on_here(place) in self.p.blocks:
            return f"goto {self.label(following)};"
        return f"return FAR(0x{following[1]:04x});"

    def call(self, start, place):
        """The call puts the return address on the stack; if the function comes back to it, the program goes on here."""
        p, back = self.p, self.p.next_place(place)
        address = p.instruction(place).target
        target = p.destination(place, address)
        if target in p.blocks and not p.in_a_circle(start, target):             # CALL_FAR looks how deep the stack is
            function = self.function_name(p.function_of[target])
            text = f"CALL({function}, {p.number[target]}, 0x{back[1]:04x}, {self.far(back)});"
        else:
            text = f"CALL_FAR(0x{address:04x}, 0x{back[1]:04x}, {self.far(back)});"
        return f"{text} {self.go_on(place)}"

    # ---- one block ----

    def block(self, start):
        p, places = self.p, self.p.blocks[start]
        end, last = p.last(start)
        self.lines.append(f"{self.label(start)}: {{")
        if last.kind not in (HALT, MACHINE):
            self.lines.append("    u32 f;")
        if last.kind == HALT:
            self.line(f"return HALTED_AT({self.far(end)});", end)
            self.lines.append("}")
            return
        if last.kind == MACHINE:
            self.line(f"MACHINE_AT({self.far(end)});", end)
            self.lines += [f"    if (place == {self.far(way)}) goto {self.label(way)};"
                           for way in p.machine[end] if way in p.blocks and p.function_of[way] == p.function_of[start]]
            self.lines += ["    return place;", "}"]
            return

        # The flags live in f; they are loaded and stored only where another block needs them.
        known, computed = 0, False
        load = stands_alone(last) and last.kind != ENABLE       # these can leave in the middle and store f then
        for place in places:
            instruction = p.instruction(place)
            load |= bool(instruction.reads & ~known)
            if p.needed[start, place]:
                computed, known = True, known | instruction.sets
        wanted = p.wanted_after[start]
        store = "F = f; " if computed and wanted else ""
        load |= bool(store and wanted & ~known)

        extra = last.extra if last.kind in (JUMP_IF, RETURN_IF, CALL_IF) else 0
        total = p.cycles[start] + extra
        if start in p.checks:
            self.lines.append(f"    CHECK({p.number[start]}, {p.checks[start]});")
        whole_loop = self.output_loop(start)
        if whole_loop:                                         # a machine that can do the whole loop at once defines OUTPUT_LOOP
            self.lines += ["#ifdef OUTPUT_LOOP", *whole_loop, "#else"]
        if last.kind == ENABLE or not stands_alone(last):
            self.lines.append(f"    TIME({total});")
        self.lines.append(f"    REFRESH({sum(p.instruction(place).refresh for place in places if p.instruction(place).kind != REPEAT)});")
        if load:
            self.lines.append("    f = F;")

        for place in places[:-1]:
            self.plain(start, place)
        self.end_of_block(start, end, last, store, extra)
        self.lines += ["#endif", "}"] if whole_loop else ["}"]

    def output_loop(self, start):
        """Lines that do the whole loop which begins here, if all it does is to send bytes from memory to the picture chip:
        LD A,(HL) or LD A,(DE), OUT (0BEh),A, INC of that pointer, and DJNZ or DEC BC, LD A,B, OR C, JR NZ back to the start."""
        bank, address = start
        code, place, cycles = [], start, 0
        while len(code) < 14:
            instruction = self.p.instruction(place)
            code.append(instruction.text)
            cycles += instruction.cycles + instruction.extra * (instruction.kind == JUMP_IF)
            if instruction.kind == JUMP_IF:
                break
            if instruction.kind != PLAIN and not instruction.port or self.p.goes_on_here(place) is None:
                return None
            place = self.p.goes_on_here(place)
        if instruction.kind != JUMP_IF or self.p.destination(place, instruction.target) != start:
            return None
        body = [text for text in code if text != "nop"]
        for pointer in ("HL", "DE"):
            load, step = f"ld a,({pointer.lower()})", f"inc {pointer.lower()}"
            for end, counter, limit, after in (
                    ([f"djnz ${address:04x}"], "B", 0x100, ""),
                    (["dec bc", "ld a,b", "or c", f"jr nz,${address:04x}"], "BC", 0x10000, " A = 0; F = ZERO | PARITY;"),
                    (["dec bc", "ld a,b", "or c", f"jp nz,${address:04x}"], "BC", 0x10000, " A = 0; F = ZERO | PARITY;")):
                if body in ([load, "out ($be),a", step, *end], [load, step, "out ($be),a", *end]):
                    return [f"    OUTPUT_LOOP({self.far(start)}, {pointer}, {counter}, {limit:#x}, {cycles}, {instruction.extra});{after}",
                            f"    {self.go_on(place)}"]
        return None

    def line(self, code, place):
        text = f"    {code}"
        self.lines.append(f"{text:<60}/* {place[1]:04X}  {self.p.instruction(place).text} */")

    def code_of(self, start, place):
        return self.p.instruction(place).code.replace("{F}", f"0x{self.p.needed[start, place]:02x}")

    def plain(self, start, place):
        """An instruction that goes on with the next one."""
        self.line(self.code_of(start, place), place)

    def end_of_block(self, start, place, instruction, store, extra):
        p, kind = self.p, instruction.kind
        condition = instruction.condition
        not_taken = f" TIME(-{extra});" if extra else ""
        if kind == REPEAT:
            self.repeat(start, place, instruction, store)
        elif kind == READ_REFRESH or instruction.port:
            self.port(start, place, instruction, store)
        elif kind == PLAIN:
            self.plain(start, place)
            following = f"return FAR(0x{p.next_place(place)[1]:04x});" if p.changes_own_bank(place) else self.go_on(place)
            self.lines.append(f"    {store}{following}")
        elif kind == JUMP:
            self.line(store + self.jump(place, instruction.target), place)
        elif kind == JUMP_IF:
            counter = "B--; " if instruction.code else ""
            waiting = "WAITING(); " if self.waits_for_ram(place) else ""
            self.line(f"{counter}{store}if ({condition}) {{ {waiting}{self.jump(place, instruction.target)} }}{not_taken}", place)
            self.lines.append(f"    {self.go_on(place)}")
        elif kind in (CALL, RESTART):
            self.line(store + self.call(start, place), place)
        elif kind == CALL_IF:
            self.line(f"{store}if ({condition}) {{ {self.call(start, place)} }}{not_taken}", place)
            self.lines.append(f"    {self.go_on(place)}")
        elif kind == RETURN:
            self.line(f"{store}return POP_FAR();", place)
        elif kind == RETURN_FROM_INTERRUPT:
            self.line(f"{store}RESTORE_INTERRUPTS(); return POP_FAR();", place)
        elif kind == RETURN_IF:
            self.line(f"{store}if ({condition}) {{ return POP_FAR(); }}{not_taken}", place)
            self.lines.append(f"    {self.go_on(place)}")
        elif kind == JUMP_TO_REGISTER:
            self.line(f"{store}return GO({instruction.target});", place)
        elif kind == DISABLE:
            self.line(f"IFF1 = IFF2 = 0; {store}{self.go_on(place)}", place)
        elif kind == ENABLE:
            self.line(f"{store}ENABLE_INTERRUPTS({self.far(p.next_place(place))}); {self.go_on(place)}", place)

    def repeat(self, start, place, instruction, store):
        here, code = self.far(place), self.code_of(start, place).rstrip(";")
        if code.startswith("OUTI("):                                            # OTIR: blocks for the picture chip
            self.line(f"OTIR_AT({here}, {self.far(self.p.next_place(place))}, {code}, {instruction.condition});", place)
        elif instruction.port:
            self.line(f"PORT_REPEAT_AT({here}, {self.far(self.p.next_place(place))}, {code}, {instruction.condition});", place)
        elif code.startswith("LDI("):                                           # LDIR: the GBA copies the whole block at once
            self.line(f"LDIR_AT({here}, {code[4:-1]});", place)
        else:
            self.line(f"REPEAT_AT({here}, {code}, {instruction.condition});", place)
        self.lines.append(f"    {store}{self.go_on(place)}")

    def port(self, start, place, instruction, store):
        """Ports, and LD A,R: what they give depends on the exact time, and they can bring an interrupt."""
        here, after = self.far(place), self.far(self.p.next_place(place))
        code = self.code_of(start, place).rstrip(";")
        if code.startswith("OUT("):                                             # OUT_AT(..., port, value)
            self.line(f"OUT_AT({here}, {after}, {instruction.cycles}, {code[4:-1]});", place)
            self.lines.append(f"    {store}{self.go_on(place)}")
            return
        if code.startswith("OUTI("):
            run, end = 1, place                                                 # often there are many of them, one behind the other
            while (following := self.p.goes_on_here(end)) in self.p.blocks and self.p.instruction(following).text == "outi":
                run, end = run + 1, following
            if run > 1:
                self.lines += ["#ifdef OUTPUT_RUN", f"    OUTPUT_RUN({run}, {run * instruction.cycles});    /* so many OUTI */",
                               f"    {self.go_on(end)}", "#else"]
            self.line(f"OUTI_AT({here}, {after}, {instruction.cycles}, {code[5:-1]});", place)
            self.lines.append(f"    {store}{self.go_on(place)}")
            if run > 1:
                self.lines.append("#endif")
            return
        if code.startswith("A = IN(0x"):                  # the most frequent one: reading the buttons
            self.line(f"PORT_TO_A_AT({here}, {after}, {instruction.cycles}, 0x{self.p.byte(place[0], place[1] + 1):02x});", place)
            self.lines.append(f"    {store}{self.go_on(place)}")
            return
        self.line(f"PORT_AT({here}, {after}, {instruction.cycles}, {code});", place)
        self.lines.append(f"    {store}{self.go_on(place)}")

    def waits_for_ram(self, place):
        """JR NZ or JR Z back to a loop that only looks at one byte of RAM.  Only an interrupt can end it, so a machine may let the
        rest of the time slice pass at once.  The five patterns are those of the 8-bit engine of the GBA."""
        bank, address = place
        if self.p.byte(bank, address) not in (0x20, 0x28):
            return False
        head = self.p.instruction(place).target
        if slot(head) != slot(address):
            return False
        code = [self.p.byte(bank, head + i) for i in range(4)]
        return {
            0xF9: code[0] == 0x3A and code[3] == 0xFE,                    # ld a,(nn) / cp n / jr
            0xFA: code[0] == 0x3A and code[3] in (0xB7, 0xA7),            # ld a,(nn) / or a / jr
            0xFD: code[0] == 0xBE,                                        # cp (hl) / jr
            0xFC: code[0] == 0x7E and code[1] in (0xB7, 0xA7),            # ld a,(hl) / or a / jr
            0xFB: code[0] == 0x7E and code[1] == 0xFE,                    # ld a,(hl) / cp n / jr
        }.get(self.p.byte(bank, address + 1), False)

    def tables(self):
        """Where every check is, sorted, so that the runtime finds a place by dividing the list in half."""
        p = self.p
        entries = sorted(p.checks)
        self.lines += ["", f"static Z80Function *const functions[] = {{ {', '.join(self.function_name(i) for i in range(len(p.functions)))} }};"]
        self.lines += c_table("u16 entry_address[]", [f"0x{address:04x}" for _, address in entries])
        self.lines += c_table("u16 entry_function[]", [str(p.function_of[place]) for place in entries])
        self.lines += c_table("u16 entry_number[]", [str(p.number[place]) for place in entries])
        banks = max(bank for bank, _ in entries) + 1
        first = [next((i for i, place in enumerate(entries) if place[0] >= bank), len(entries)) for bank in range(banks + 1)]
        self.lines.append("/* the first entry of each bank */")
        self.lines += c_table("u16 first_entry[]", list(map(str, first)))
        self.lines += [f"const struct Z80Program {self.name}_program = {{",
                       f"    functions, {banks}, first_entry, entry_address, entry_function, entry_number", "};"]


def read_places(path):
    with open(path, encoding="ascii") as places_file:
        return [tuple(int(word, 16) for word in line.split()) for line in places_file if line.strip()]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("image")
    parser.add_argument("out")
    parser.add_argument("name")
    parser.add_argument("--places")
    parser.add_argument("--write-places")
    parser.add_argument("--bank", nargs=2, action="append", default=[])
    parser.add_argument("--machine")
    args = parser.parse_args()

    program = Program(read_file(args.image), {int(number, 16): read_file(path) for number, path in args.bank},
                      read_places(args.machine) if args.machine else ())
    program.find([RESET, INTERRUPT, PAUSE_BUTTON])
    if args.places:
        program.add_unnamed(read_places(args.places))
    program.split()
    program.find_flags()
    program.find_circles()
    program.place_checks()
    Writer(program, args.name).write(args.out)
    if args.write_places:
        with open(args.write_places, "w", encoding="ascii") as places_file:
            places_file.writelines(f"{bank:02x} {address:04x}\n" for bank, address in sorted(program.unnamed))
    print(f"{len(program.functions)} functions, {len(program.blocks)} blocks, {sum(map(len, program.blocks.values()))} instructions, "
          f"{len(program.checks)} checks, {len(program.unnamed)} unnamed places")


if __name__ == "__main__":
    main()
