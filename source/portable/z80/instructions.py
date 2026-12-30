"""The instructions of the Z80 as a table: how long, how much time, what they do in C, what they mean for the flags.

decode() is used twice: translate.py turns the program of a cartridge into C with it, and interpreter.py writes the small
interpreter that runs whatever the translator did not find.  So both always agree.

The C text uses the names of z80.h: registers A, HL, IXH ..., RD(address), WR(address, value), and one operation per kind of
instruction, like ADD8(value, flags).  "{F}" stands for the flags that somebody will read later; the operation computes only
these.  In the C text, f is the flag register.

The numbers x, y, z, p, q are the usual way to read a Z80 opcode: bits 7-6, 5-3, 2-0, and y split into bits 5-4 and 3.
"""
from dataclasses import dataclass

# the flag register
CARRY, SUBTRACT, PARITY, FLAG_3, HALF, FLAG_5, ZERO, SIGN = (1 << bit for bit in range(8))
ALL_FLAGS = 0xFF

# kinds of instructions
PLAIN = "plain"                    # goes on with the next one
JUMP = "jump"
JUMP_IF = "jump if"
CALL = "call"
CALL_IF = "call if"
RESTART = "restart"                # a call to one of eight fixed addresses
RETURN = "return"
RETURN_IF = "return if"
RETURN_FROM_INTERRUPT = "return from interrupt"
JUMP_TO_REGISTER = "jump to register"
REPEAT = "repeat"                  # LDIR and its relatives
HALT = "halt"
DISABLE, ENABLE = "di", "ei"       # interrupts
READ_REFRESH = "ld a,r"            # needs the time
MACHINE = "machine"                # translate.py --machine: the machine does this one, and a whole loop with it

NEVER_GOES_ON = (JUMP, RETURN, RETURN_FROM_INTERRUPT, JUMP_TO_REGISTER)
CALLS = (CALL, CALL_IF, RESTART)

UNKNOWN_ADDRESS = "?"              # Instruction.writes: somewhere


@dataclass
class Instruction:
    length: int
    cycles: int                    # T states; without the extra ones of a taken branch or a repetition
    text: str                      # as an assembler writes it
    code: str = ""                 # in C
    reads: int = 0                 # flags it needs to do its work; flags that it leaves alone are in neither of the two
    sets: int = 0
    kind: str = PLAIN
    target: int | str | None = None        # address, or a register for JUMP_TO_REGISTER
    condition: str = ""            # in C
    extra: int = 0                 # T states more when the branch is taken, or per repetition
    refresh: int = 1               # how much the refresh register goes up
    port: bool = False             # reads or writes a port
    writes: int | str | None = None        # address in memory: a number, a register, or UNKNOWN_ADDRESS


REGISTERS = ("B", "C", "D", "E", "H", "L", None, "A")              # None: (HL)
PAIRS = ("BC", "DE", "HL", "SP")
PAIRS_ON_STACK = ("BC", "DE", "HL", "AF")
CONDITIONS = ("NZ", "Z", "NC", "C", "PO", "PE", "P", "M")
CONDITION_FLAGS = (ZERO, ZERO, CARRY, CARRY, PARITY, PARITY, SIGN, SIGN)
FLAG_NAMES = {ZERO: "ZERO", CARRY: "CARRY", PARITY: "PARITY", SIGN: "SIGN"}
CONDITION_CODES = tuple(f"f & {FLAG_NAMES[flag]}" if y & 1 else f"!(f & {FLAG_NAMES[flag]})"
                        for y, flag in enumerate(CONDITION_FLAGS))
ARITHMETIC = ("ADD8", "ADC8", "SUB8", "SBC8", "AND8", "XOR8", "OR8", "CP8")
ARITHMETIC_TEXT = ("add a,", "adc a,", "sub ", "sbc a,", "and ", "xor ", "or ", "cp ")
SHIFTS = ("RLC", "RRC", "RL", "RR", "SLA", "SRA", "SLL", "SRL")

# what an instruction sets when it leaves these flags alone
KEEPS_CARRY = ALL_FLAGS & ~CARRY
KEEPS_SZP = ALL_FLAGS & ~(SIGN | ZERO | PARITY)


def decode(byte, address, operands_as_names=False):
    """The instruction at an address.  byte(i): its byte number i.

    operands_as_names: write n8, n16 and d8 instead of the numbers, for the interpreter.
    """
    index = None                                          # IX or IY after a prefix
    start = 0                                             # place of the opcode
    while byte(start) in (0xDD, 0xFD):
        if byte(start + 1) in (0xDD, 0xFD):               # a prefix before a prefix does nothing
            return Instruction(1, 4, "nop")
        index = "IX" if byte(start) == 0xDD else "IY"
        start += 1
    reader = _Reader(byte, address, start, index, operands_as_names)
    opcode = byte(start)
    if opcode == 0xCB:
        return _bit_group(reader)
    if opcode == 0xED:
        return _extended_group(reader)
    return _main_group(reader, opcode)


class _Reader:
    """The operands of one instruction."""

    def __init__(self, byte, address, start, index, as_names):
        self.byte, self.address, self.start, self.index, self.as_names = byte, address, start, index, as_names
        self.prefix_cycles, self.refresh = 4 * start, 1 + start

    def number8(self, at):
        return "n8" if self.as_names else f"0x{self.byte(at):02x}"

    def value16(self, at):
        return None if self.as_names else self.byte(at) | self.byte(at + 1) << 8

    def number16(self, at):
        return "n16" if self.as_names else f"0x{self.value16(at):04x}"

    def indexed(self, at):
        """The address IX+d or IY+d."""
        if self.as_names:
            return f"(u16)({self.index} + (s8)d8)"
        distance = self._signed(at)
        return f"(u16)({self.index} {'+' if distance > 0 else '-'} {abs(distance)})" if distance else self.index

    def relative(self, at):
        """The target of JR and DJNZ."""
        return None if self.as_names else (self.address + at + 1 + self._signed(at)) & 0xFFFF

    def _signed(self, at):
        value = self.byte(at)
        return value - 256 if value > 127 else value

    def name(self, register):
        """H and L mean the halves of IX or IY after a prefix."""
        return self.index + register if self.index and register in ("H", "L") else register

    def text(self, address_or_value):
        """An operand in assembler text."""
        return address_or_value.replace("(u16)(", "").replace(")", "").replace("0x", "$").replace(" ", "").lower()


def _main_group(r, opcode):
    x, y, z = opcode >> 6, opcode >> 3 & 7, opcode & 7
    p, q = y >> 1, y & 1
    size = 1 + r.start                                    # with the prefix, without operands
    pointer = r.index or "HL"                             # what HL means here

    def make(operand_bytes, cycles, text, code="", **more):
        return Instruction(size + operand_bytes, cycles + r.prefix_cycles, text, code, refresh=r.refresh, **more)

    if x == 0 and z == 0:
        if y == 0:
            return make(0, 4, "nop")
        if y == 1:
            return make(0, 4, "ex af,af'", "EXAF();", reads=ALL_FLAGS, sets=ALL_FLAGS)
        target = r.relative(size)
        where = f"${target:04x}" if target is not None else ""
        if y == 2:
            return make(1, 8, f"djnz {where}", "B--;", kind=JUMP_IF, target=target, condition="B", extra=5)
        if y == 3:
            return make(1, 12, f"jr {where}", kind=JUMP, target=target)
        return make(1, 7, f"jr {CONDITIONS[y - 4].lower()},{where}", kind=JUMP_IF, target=target,
                    condition=CONDITION_CODES[y - 4], reads=CONDITION_FLAGS[y - 4], extra=5)

    if x == 0 and z == 1:
        pair = pointer if p == 2 else PAIRS[p]
        if q == 0:
            return make(2, 10, f"ld {pair.lower()},{r.text(r.number16(size))}", f"{pair} = {r.number16(size)};")
        return make(0, 11, f"add {pointer.lower()},{pair.lower()}", f"ADD16({pointer}, {pair}, {{F}});",
                    sets=KEEPS_SZP)

    if x == 0 and z == 2:
        if p < 2:
            pair = PAIRS[p]
            if q:
                return make(0, 7, f"ld a,({pair.lower()})", f"A = RD({pair});")
            return make(0, 7, f"ld ({pair.lower()}),a", f"WR({pair}, A);", writes=pair)
        address = r.number16(size)
        writes = None if q else UNKNOWN_ADDRESS if r.as_names else r.value16(size)
        if p == 2:
            if q:
                return make(2, 16, f"ld {pointer.lower()},({r.text(address)})", f"{pointer} = RD16({address});")
            return make(2, 16, f"ld ({r.text(address)}),{pointer.lower()}", f"WR16({address}, {pointer});", writes=writes)
        if q:
            return make(2, 13, f"ld a,({r.text(address)})", f"A = RD({address});")
        return make(2, 13, f"ld ({r.text(address)}),a", f"WR({address}, A);", writes=writes)

    if x == 0 and z == 3:
        pair = pointer if p == 2 else PAIRS[p]
        return make(0, 6, f"{'dec' if q else 'inc'} {pair.lower()}", f"{pair}{'--' if q else '++'};")

    if x == 0 and z in (4, 5):
        operation, text = ("INC8", "inc") if z == 4 else ("DEC8", "dec")
        flags = {"reads": 0, "sets": KEEPS_CARRY}
        if y == 6 and r.index:
            address = r.indexed(size)
            return Instruction(size + 1, 23, f"{text} ({r.text(address)})",
                               f"{{ u32 at = {address}; WR(at, {operation}(RD(at), {{F}})); }}",
                               refresh=r.refresh, writes=UNKNOWN_ADDRESS, **flags)
        if y == 6:
            return make(0, 11, f"{text} (hl)", f"{{ u32 at = HL; WR(at, {operation}(RD(at), {{F}})); }}", writes="HL", **flags)
        register = r.name(REGISTERS[y])
        return make(0, 4, f"{text} {register.lower()}", f"{register} = {operation}({register}, {{F}});", **flags)

    if x == 0 and z == 6:
        if y == 6 and r.index:
            address, value = r.indexed(size), r.number8(size + 1)
            return Instruction(size + 2, 19, f"ld ({r.text(address)}),{r.text(value)}", f"WR({address}, {value});",
                               refresh=r.refresh, writes=UNKNOWN_ADDRESS)
        value = r.number8(size)
        if y == 6:
            return make(1, 10, f"ld (hl),{r.text(value)}", f"WR(HL, {value});", writes="HL")
        register = r.name(REGISTERS[y])
        return make(1, 7, f"ld {register.lower()},{r.text(value)}", f"{register} = {value};")

    if x == 0:
        name, reads, sets = (
            ("RLCA", 0, KEEPS_SZP), ("RRCA", 0, KEEPS_SZP), ("RLA", CARRY, KEEPS_SZP), ("RRA", CARRY, KEEPS_SZP),
            ("DAA", HALF | SUBTRACT | CARRY, ALL_FLAGS & ~SUBTRACT), ("CPL", 0, HALF | SUBTRACT | FLAG_3 | FLAG_5),
            ("SCF", 0, KEEPS_SZP), ("CCF", CARRY, KEEPS_SZP))[y]
        return make(0, 4, name.lower(), f"{name}({{F}});", reads=reads, sets=sets)

    if x == 1:
        if opcode == 0x76:
            return make(0, 4, "halt", kind=HALT)
        to, source = REGISTERS[y], REGISTERS[z]
        if to is None and r.index:
            address = r.indexed(size)
            return Instruction(size + 1, 19, f"ld ({r.text(address)}),{source.lower()}", f"WR({address}, {source});",
                               refresh=r.refresh, writes=UNKNOWN_ADDRESS)
        if to is None:
            return make(0, 7, f"ld (hl),{source.lower()}", f"WR(HL, {source});", writes="HL")
        if source is None and r.index:
            address = r.indexed(size)
            return Instruction(size + 1, 19, f"ld {to.lower()},({r.text(address)})", f"{to} = RD({address});", refresh=r.refresh)
        if source is None:
            return make(0, 7, f"ld {to.lower()},(hl)", f"{to} = RD(HL);")
        to, source = r.name(to), r.name(source)
        return make(0, 4, f"ld {to.lower()},{source.lower()}", "" if to == source else f"{to} = {source};")

    if x == 2 or z == 6:                                  # arithmetic with A
        flags = {"reads": CARRY if y in (1, 3) else 0, "sets": ALL_FLAGS}
        if x == 3:
            value = r.number8(size)
            return make(1, 7, ARITHMETIC_TEXT[y] + r.text(value), f"{ARITHMETIC[y]}({value}, {{F}});", **flags)
        if z == 6 and r.index:
            address = r.indexed(size)
            return Instruction(size + 1, 19, f"{ARITHMETIC_TEXT[y]}({r.text(address)})",
                               f"{ARITHMETIC[y]}(RD({address}), {{F}});", refresh=r.refresh, **flags)
        if z == 6:
            return make(0, 7, f"{ARITHMETIC_TEXT[y]}(hl)", f"{ARITHMETIC[y]}(RD(HL), {{F}});", **flags)
        register = r.name(REGISTERS[z])
        return make(0, 4, ARITHMETIC_TEXT[y] + register.lower(), f"{ARITHMETIC[y]}({register}, {{F}});", **flags)

    condition = {"condition": CONDITION_CODES[y], "reads": CONDITION_FLAGS[y]}
    if z == 0:
        return make(0, 5, f"ret {CONDITIONS[y].lower()}", kind=RETURN_IF, extra=6, **condition)

    if z == 1:
        pair = pointer if p == 2 else PAIRS_ON_STACK[p]
        if q == 0:
            if p == 3:
                return make(0, 10, "pop af", "POPAF();", sets=ALL_FLAGS)
            return make(0, 10, f"pop {pair.lower()}", f"{pair} = POP();")
        if p == 0:
            return make(0, 10, "ret", kind=RETURN)
        if p == 1:
            return make(0, 4, "exx", "EXX();")
        if p == 2:
            return make(0, 4, f"jp ({pointer.lower()})", kind=JUMP_TO_REGISTER, target=pointer)
        return make(0, 6, f"ld sp,{pointer.lower()}", f"SP = {pointer};")

    if z in (2, 4) or opcode in (0xC3, 0xCD):
        target = r.value16(size)
        where = r.text(r.number16(size))
        if z == 2:
            return make(2, 10, f"jp {CONDITIONS[y].lower()},{where}", kind=JUMP_IF, target=target, **condition)
        if z == 4:
            return make(2, 10, f"call {CONDITIONS[y].lower()},{where}", kind=CALL_IF, target=target, extra=7, **condition)
        if opcode == 0xC3:
            return make(2, 10, f"jp {where}", kind=JUMP, target=target)
        return make(2, 17, f"call {where}", kind=CALL, target=target)

    if z == 3:
        port = r.number8(size)
        if y == 2:
            return make(1, 11, f"out ({r.text(port)}),a", f"OUT({port}, A);", port=True)
        if y == 3:
            return make(1, 11, f"in a,({r.text(port)})", f"A = IN({port});", port=True)
        if y == 4:
            return make(0, 19, f"ex (sp),{pointer.lower()}",
                        f"{{ u32 v = RD16(SP); WR16(SP, {pointer}); {pointer} = v; }}")
        if y == 5:
            return make(0, 4, "ex de,hl", "EXDEHL();")
        return make(0, 4, "di" if y == 6 else "ei", kind=DISABLE if y == 6 else ENABLE)

    if z == 5:
        if p == 3:
            return make(0, 11, "push af", "PUSHAF();", reads=ALL_FLAGS)
        pair = pointer if p == 2 else PAIRS_ON_STACK[p]
        return make(0, 11, f"push {pair.lower()}", f"PUSH({pair});")

    return make(0, 11, f"rst ${y * 8:02x}", kind=RESTART, target=y * 8)


def _bit_group(r):
    """Opcodes after CB: shifts, and BIT, RES, SET.  After DD CB or FD CB the distance stands before the opcode."""
    opcode = r.byte(r.start + 2 if r.index else 1)
    x, y, z = opcode >> 6, opcode >> 3 & 7, opcode & 7
    register = REGISTERS[z]
    address = r.indexed(r.start + 1) if r.index else "HL"
    in_memory = bool(r.index) or register is None
    length = r.start + 3 if r.index else 2
    place = f"({r.text(address)})" if in_memory else register.lower()

    if x == 1:
        value = f"RD({address})" if in_memory else register
        return Instruction(length, 20 if r.index else 12 if in_memory else 8, f"bit {y},{place}",
                           f"BIT8({value}, {y}, {{F}});", sets=KEEPS_CARRY, refresh=2)

    def change(value):
        if x == 0:
            return f"{SHIFTS[y]}({value}, {{F}})"
        return f"{value} & 0x{255 & ~(1 << y):02x}" if x == 2 else f"{value} | 0x{1 << y:02x}"

    text = f"{SHIFTS[y].lower() if x == 0 else ('res', 'set')[x - 2] + f' {y},'}{' ' if x == 0 else ''}{place}"
    flags = {"reads": CARRY if x == 0 and y in (2, 3) else 0, "sets": ALL_FLAGS if x == 0 else 0}
    if not in_memory:
        return Instruction(length, 8, text, f"{register} = {change(register)};", refresh=2, **flags)
    also = f" {register} = v;" if r.index and register else ""       # not documented: the result goes to a register too
    code = f"{{ u32 at = {address}, v = {change('RD(at)')}; WR(at, v);{also} }}"
    return Instruction(length, 23 if r.index else 15, text + (f",{register.lower()}" if also else ""), code, refresh=2,
                       writes=UNKNOWN_ADDRESS if r.index else "HL", **flags)


def _extended_group(r):
    """Opcodes after ED."""
    opcode = r.byte(r.start + 1)
    x, y, z = opcode >> 6, opcode >> 3 & 7, opcode & 7
    pair, q, register = PAIRS[y >> 1], y & 1, REGISTERS[y]

    def make(cycles, text, code="", length=2, **more):
        return Instruction(length, cycles, text, code, refresh=2, **more)

    if x == 1:
        if z == 0:
            store = f" {register} = v;" if register else ""
            return make(12, f"in {(register or 'f').lower()},(c)", f"{{ u32 v = IN(C);{store} INF(v, {{F}}); }}",
                        sets=KEEPS_CARRY, port=True)
        if z == 1:
            return make(12, f"out (c),{(register or '0').lower()}", f"OUT(C, {register or '0'});", port=True)
        if z == 2:
            return make(15, f"{'adc' if q else 'sbc'} hl,{pair.lower()}", f"{'ADC16' if q else 'SBC16'}({pair}, {{F}});",
                        reads=CARRY, sets=ALL_FLAGS)
        if z == 3:
            address = r.number16(2)
            if q:
                return make(20, f"ld {pair.lower()},({r.text(address)})", f"{pair} = RD16({address});", length=4)
            return make(20, f"ld ({r.text(address)}),{pair.lower()}", f"WR16({address}, {pair});", length=4,
                        writes=UNKNOWN_ADDRESS if r.as_names else r.value16(2))
        if z == 4:
            return make(8, "neg", "NEG8({F});", sets=ALL_FLAGS)
        if z == 5:
            return make(14, "reti" if opcode == 0x4D else "retn", kind=RETURN_FROM_INTERRUPT)
        if z == 6:
            mode = (0, 0, 1, 2)[y & 3]
            return make(8, f"im {mode}", f"IM({mode});")
        if y == 0:
            return make(9, "ld i,a", "REGISTER_I = A;")
        if y == 1:
            return make(9, "ld r,a", "SET_REFRESH(A);")
        if y == 2:
            return make(9, "ld a,i", "A = REGISTER_I; LDAIR({F});", sets=ALL_FLAGS & ~(CARRY | FLAG_3 | FLAG_5))
        if y == 3:
            return make(9, "ld a,r", "A = GET_REFRESH(); LDAIR({F});", sets=ALL_FLAGS & ~(CARRY | FLAG_3 | FLAG_5),
                        kind=READ_REFRESH)
        if y < 6:
            name = ("RRD", "RLD")[y - 4]
            return make(18, name.lower(), f"{name}8({{F}});", sets=KEEPS_CARRY, writes="HL")
        return make(8, "nop")

    if x == 2 and y >= 4 and z < 4:                       # LDI, CPI, INI, OUTI and the other seven, with and without repetition
        down, repeats = y & 1, y >= 6
        name = (("LDI", "CPI", "INI", "OUTI"), ("LDD", "CPD", "IND", "OUTD"))[down][z]
        sets = (ALL_FLAGS & ~(SIGN | ZERO | CARRY), KEEPS_CARRY, ZERO | SUBTRACT, ZERO | SUBTRACT)[z]
        long_name = {"LDI": "ldir", "LDD": "lddr", "CPI": "cpir", "CPD": "cpdr",
                     "INI": "inir", "IND": "indr", "OUTI": "otir", "OUTD": "otdr"}[name]
        return make(16, long_name if repeats else name.lower(), f"{name}({{F}});", sets=sets,
                    kind=REPEAT if repeats else PLAIN, extra=5 if repeats else 0, port=z > 1,
                    condition=("BC", "BC && !(f & ZERO)", "B", "B")[z], writes=("DE", None, "HL", None)[z])
    return make(8, "nop")
