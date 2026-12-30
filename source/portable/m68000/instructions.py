"""The instructions of the 68000: how they are written, how long they take, what they read and change.

decode(word, address) makes an Instruction.  What an instruction does in C stands in write_c.py.

Times are those of the processor's manual.  Multiplication and division take a time that depends on the numbers; here they
always take the average.
"""
from dataclasses import dataclass, field

# flags
X, N, Z, V, C = 16, 8, 4, 2, 1
ALL_FLAGS = X | N | Z | V | C
NZVC = N | Z | V | C

# kinds of instructions: how the program goes on
PLAIN = "plain"                        # with the next one
JUMP, JUMP_IF = "jump", "jump if"      # BRA and JMP; Bcc
LOOP = "loop"                          # DBcc
CALL = "call"                          # BSR and JSR
JUMP_COMPUTED, CALL_COMPUTED = "jump computed", "call computed"          # the target is only known while the program runs
RETURN, RETURN_FROM_EXCEPTION, RETURN_WITH_FLAGS = "return", "return from exception", "return with flags"      # RTS, RTE, RTR
TRAP = "trap"
SET_STATUS = "set status"              # writes the whole status register: an interrupt may follow
STOP = "stop"
UNKNOWN = "unknown"                    # no instruction of the 68000

NEVER_GOES_ON = {JUMP, JUMP_COMPUTED, RETURN, RETURN_FROM_EXCEPTION, RETURN_WITH_FLAGS, UNKNOWN}
CALLS = {CALL, CALL_COMPUTED}

CONDITIONS = ("t", "f", "hi", "ls", "cc", "cs", "ne", "eq", "vc", "vs", "pl", "mi", "ge", "lt", "gt", "le")
CONDITION_READS = {"t": 0, "f": 0, "hi": C | Z, "ls": C | Z, "cc": C, "cs": C, "ne": Z, "eq": Z, "vc": V, "vs": V, "pl": N, "mi": N,
                   "ge": N | V, "lt": N | V, "gt": N | V | Z, "le": N | V | Z}
OPPOSITE = {CONDITIONS[i]: CONDITIONS[i ^ 1] for i in range(16)}

SIZE_LETTER = {1: "b", 2: "w", 4: "l"}

# addressing modes
DATA, ADDRESS, INDIRECT, AFTER, BEFORE, OFFSET, INDEX, SHORT, LONG, PC_OFFSET, PC_INDEX, IMMEDIATE = range(12)
# time to read an operand: byte or word, long
READ_TIME = ((0, 0), (0, 0), (4, 8), (4, 8), (6, 10), (8, 12), (10, 14), (8, 12), (12, 16), (8, 12), (10, 14), (4, 8))
WRITE_TIME = ((0, 0), (0, 0), (4, 8), (4, 8), (4, 8), (8, 12), (10, 14), (8, 12), (12, 16))
LEA_TIME = {INDIRECT: 4, OFFSET: 8, INDEX: 12, SHORT: 8, LONG: 12, PC_OFFSET: 8, PC_INDEX: 12}
JMP_TIME = {INDIRECT: 8, OFFSET: 10, INDEX: 14, SHORT: 10, LONG: 12, PC_OFFSET: 10, PC_INDEX: 14}
MOVEM_TIME = {INDIRECT: 8, AFTER: 8, BEFORE: 8, OFFSET: 12, INDEX: 14, SHORT: 12, LONG: 16, PC_OFFSET: 12, PC_INDEX: 14}
MULTIPLY_TIME, DIVIDE_UNSIGNED_TIME, DIVIDE_SIGNED_TIME = 54, 120, 140


@dataclass
class Operand:
    mode: int
    size: int
    register: int = 0                  # number of the data or address register
    value: int = 0                     # the constant, the offset, or the address itself for SHORT, LONG, PC_OFFSET, PC_INDEX
    index: str = ""                    # "D3" or "A2" for the indexed modes
    index_is_long: bool = False

    @property
    def is_register(self):
        return self.mode in (DATA, ADDRESS)

    @property
    def is_memory(self):
        return not self.is_register and self.mode != IMMEDIATE

    @property
    def is_constant_address(self):
        return self.mode in (SHORT, LONG, PC_OFFSET)

    @property
    def step(self):
        """How far (An)+ and -(An) go.  The stack pointer stays even."""
        return 2 if self.size == 1 and self.register == 7 else self.size

    def registers(self):
        """The registers whose change changes the operand."""
        if self.mode == DATA:
            return {f"D{self.register}"}
        if self.mode in (IMMEDIATE, SHORT, LONG, PC_OFFSET):
            return set()
        if self.mode == PC_INDEX:
            return {self.index}
        return {f"A{self.register}"} | ({self.index} if self.index else set())

    def text(self):
        index = f",{self.index.lower()}.{'l' if self.index_is_long else 'w'}" if self.index else ""
        offset = f"-${-self.value:x}" if self.value < 0 else f"${self.value:x}"
        register = "sp" if self.register == 7 else f"a{self.register}"
        return {
            DATA: f"d{self.register}", ADDRESS: register, INDIRECT: f"({register})", AFTER: f"({register})+", BEFORE: f"-({register})",
            OFFSET: f"{offset}({register})", INDEX: f"{offset}({register}{index})", SHORT: f"(${self.value & 0xFFFFFF:x}).w",
            LONG: f"(${self.value:x}).l", PC_OFFSET: f"${self.value:x}(pc)", PC_INDEX: f"${self.value:x}(pc{index})",
            IMMEDIATE: f"#{offset}",
        }[self.mode]


@dataclass
class Instruction:
    address: int
    length: int                        # bytes
    name: str                          # "move", "add", ...
    size: int = 0
    source: Operand | None = None
    destination: Operand | None = None
    kind: str = PLAIN
    cycles: int = 0
    taken_cycles: int = 0              # of JUMP_IF and LOOP when they jump
    sets: int = 0                      # flags
    reads: int = 0
    condition: str = ""                # one of CONDITIONS
    target: int | None = None          # where a jump or call goes, if that is known
    registers: list = field(default_factory=list)          # MOVEM: in the order in which they are moved
    count: int = 0                     # constant count of a shift; number of a trap
    text: str = ""


def sign(value, size):
    top = 1 << (8 * size - 1)
    return ((value & (2 * top - 1)) ^ top) - top


class Decoder:
    def __init__(self, word, address):
        self.word = word
        self.address = address
        self.at = 1                    # the next word that has not been used

    def next(self):
        value = self.word(self.at)
        self.at += 1
        return value

    def next_long(self):
        high = self.next()
        return high << 16 | self.next()

    def constant(self, size):
        if size == 4:
            return self.next_long()
        return self.next() & (0xFF if size == 1 else 0xFFFF)

    def operand(self, mode, register, size):
        """The effective address with these six bits, or None if there is none."""
        if mode == 7:
            mode = (SHORT, LONG, PC_OFFSET, PC_INDEX, IMMEDIATE)[register] if register < 5 else None
        if mode is None:
            return None
        here = self.address + 2 * self.at
        if mode == OFFSET:
            return Operand(mode, size, register, sign(self.next(), 2))
        if mode == SHORT:
            return Operand(mode, size, value=sign(self.next(), 2) & 0xFFFFFFFF)
        if mode == LONG:
            return Operand(mode, size, value=self.next_long())
        if mode == PC_OFFSET:
            return Operand(mode, size, value=here + sign(self.next(), 2))
        if mode == IMMEDIATE:
            return Operand(mode, size, value=self.constant(size))
        if mode in (INDEX, PC_INDEX):
            extension = self.next()
            name = f"{'A' if extension & 0x8000 else 'D'}{extension >> 12 & 7}"
            offset = sign(extension, 1)
            return Operand(mode, size, register if mode == INDEX else 0, offset if mode == INDEX else here + offset, name,
                           bool(extension & 0x800))
        return Operand(mode, size, register)


def read_time(operand):
    return READ_TIME[operand.mode][operand.size == 4]


def decode(word, address):
    """word(i) gives the i-th 16 bit word from the address on."""
    decoder = Decoder(word, address)
    instruction = _decode(decoder, word(0), address)
    if instruction is None:
        return Instruction(address, 2, "dc.w", kind=UNKNOWN, text=f"dc.w ${word(0):04x}")
    instruction.address = address
    instruction.length = 2 * decoder.at
    if not instruction.text:
        size = f".{SIZE_LETTER[instruction.size]}" if instruction.size else ""
        operands = ",".join(operand.text() for operand in (instruction.source, instruction.destination) if operand)
        instruction.text = f"{instruction.name}{size} {operands}".rstrip()
    return instruction


def _decode(d, op, address):
    group, mode, register, high = op >> 12, op >> 3 & 7, op & 7, op >> 9 & 7
    size = (1, 2, 4, 0)[op >> 6 & 3]
    if group == 0:
        return _group_0(d, op, mode, register, high, size)
    if group in (1, 2, 3):
        return _move(d, op, {1: 1, 2: 4, 3: 2}[group])
    if group == 4:
        return _group_4(d, op, mode, register, high, size)
    if group == 5:
        return _group_5(d, op, address, mode, register, high, size)
    if group == 6:
        return _branch(d, op, address)
    if group == 7:
        if op & 0x100:
            return None
        return Instruction(0, 0, "moveq", 0, Operand(IMMEDIATE, 4, value=sign(op, 1) & 0xFFFFFFFF), Operand(DATA, 4, high), cycles=4,
                           sets=NZVC, text=f"moveq #{_number(sign(op, 1))},d{high}")
    if group in (8, 12) and op >> 6 & 3 == 3:
        return _multiply_divide(d, op, mode, register, high, group == 12)
    if group in (8, 12) and op & 0x1F0 == 0x100:
        return _decimal(op, register, high, "sbcd" if group == 8 else "abcd")
    if group == 12 and op & 0x100 and mode < 2 and op >> 6 & 3 in (1, 2):
        return _exchange(op, mode, register, high)
    if group == 11:
        return _compare(d, op, mode, register, high, size)
    if group in (8, 12):
        return _arithmetic(d, op, mode, register, high, size, "or" if group == 8 else "and")
    if group in (9, 13):
        return _add_subtract(d, op, mode, register, high, size, "sub" if group == 9 else "add")
    if group == 14:
        return _shift(d, op, mode, register, high, size)
    return None


def _number(value):
    return f"-${-value:x}" if value < 0 else f"${value:x}"


def _group_0(d, op, mode, register, high, size):
    """Operations with a constant, single bits, MOVEP."""
    if op & 0x138 == 0x108:
        return _movep(d, op, register, high)
    if op & 0x100 or high == 4:
        return _bit(d, op, mode, register, high)
    name = ("ori", "andi", "subi", "addi", None, "eori", "cmpi", None)[high]
    if name is None or not size:
        return None
    if op & 0x3F == 0x3C and name in ("ori", "andi", "eori"):
        if size == 4:
            return None
        whole = size == 2                                 # the status register, or only the flags
        value = d.constant(size)
        return Instruction(0, 0, name, size, Operand(IMMEDIATE, size, value=value), kind=SET_STATUS if whole else PLAIN, cycles=20,
                           sets=ALL_FLAGS, reads=ALL_FLAGS, text=f"{name} #${value:x},{'sr' if whole else 'ccr'}")
    source = Operand(IMMEDIATE, size, value=d.constant(size))
    destination = d.operand(mode, register, size)
    if destination is None or destination.mode == ADDRESS or destination.mode > LONG:
        return None
    if name == "cmpi":
        cycles = (14 if destination.mode == DATA else 12) if size == 4 else 8
    elif destination.mode == DATA:
        cycles = 16 if size == 4 else 8
    else:
        cycles = 20 if size == 4 else 12
    sets = ALL_FLAGS if name in ("subi", "addi") else NZVC
    return Instruction(0, 0, name, size, source, destination, cycles=cycles + read_time(destination), sets=sets)


def _bit(d, op, mode, register, high):
    name = ("btst", "bchg", "bclr", "bset")[op >> 6 & 3]
    size = 4 if mode == 0 else 1
    dynamic = op & 0x100
    source = Operand(DATA, 4, high) if dynamic else Operand(IMMEDIATE, 1, value=d.next() & (31 if size == 4 else 7))
    destination = d.operand(mode, register, size)
    if destination is None or destination.mode == ADDRESS or (destination.mode > LONG and name != "btst"):
        return None
    if destination.mode == IMMEDIATE and not dynamic:
        return None
    if size == 4:
        cycles = {"btst": 6, "bchg": 8, "bclr": 10, "bset": 8}[name]
    else:
        cycles = (4 if name == "btst" else 8) + read_time(destination)
    return Instruction(0, 0, name, 0, source, destination, cycles=cycles + (0 if dynamic else 4), sets=Z)


def _movep(d, op, register, high):
    size = 4 if op & 0x40 else 2
    memory, data = Operand(OFFSET, size, register, sign(d.next(), 2)), Operand(DATA, size, high)
    source, destination = (data, memory) if op & 0x80 else (memory, data)
    return Instruction(0, 0, "movep", size, source, destination, cycles=24 if size == 4 else 16)


def _move(d, op, size):
    source = d.operand(op >> 3 & 7, op & 7, size)
    if source is None or (source.mode == ADDRESS and size == 1):
        return None
    destination = d.operand(op >> 6 & 7, op >> 9 & 7, size)
    if destination is None or destination.mode > LONG or (destination.mode == ADDRESS and size == 1):
        return None
    to_address = destination.mode == ADDRESS
    return Instruction(0, 0, "movea" if to_address else "move", size, source, destination,
                       cycles=4 + read_time(source) + WRITE_TIME[destination.mode][size == 4], sets=0 if to_address else NZVC)


def _group_4(d, op, mode, register, high, size):
    if op & 0x1C0 == 0x1C0:
        source = d.operand(mode, register, 4)
        if source is None or source.mode not in LEA_TIME:
            return None
        return Instruction(0, 0, "lea", 0, source, Operand(ADDRESS, 4, high), cycles=LEA_TIME[source.mode])
    if op & 0x100:                                        # CHK: no game uses it
        return None
    if op & 0xFF00 == 0x4E00:
        return _group_4e(d, op, mode, register)
    if size and high < 4 or high == 5 and size:
        name = ("negx", "clr", "neg", "not", None, "tst")[high]
        destination = d.operand(mode, register, size)
        if destination is None or destination.mode == ADDRESS or destination.mode > LONG:
            return None
        if name == "tst":
            cycles = 4
        elif destination.mode == DATA:
            cycles = 6 if size == 4 else 4
        else:
            cycles = 12 if size == 4 else 8
        return Instruction(0, 0, name, size, None, destination, cycles=cycles + read_time(destination),
                           sets=ALL_FLAGS if name in ("neg", "negx") else NZVC, reads=X | Z if name == "negx" else 0)
    if high == 5:                                         # TAS
        destination = d.operand(mode, register, 1)
        if op & 0x3F == 0x3C or destination is None or destination.mode == ADDRESS or destination.mode > LONG:
            return None
        return Instruction(0, 0, "tas", 1, None, destination, cycles=4 if destination.mode == DATA else 14 + read_time(destination),
                           sets=NZVC)
    if high in (0, 2, 3) and not size:
        return _status(d, mode, register, high)
    if high == 4 and op & 0xC0 == 0:
        destination = d.operand(mode, register, 1)
        if destination is None or destination.mode == ADDRESS or destination.mode > LONG:
            return None
        return Instruction(0, 0, "nbcd", 1, None, destination, cycles=6 if destination.mode == DATA else 8 + read_time(destination),
                           sets=ALL_FLAGS, reads=X | Z)
    if op & 0xFF8 == 0x840:
        return Instruction(0, 0, "swap", 0, None, Operand(DATA, 4, register), cycles=4, sets=NZVC)
    if op & 0xFC0 == 0x840:
        source = d.operand(mode, register, 4)
        if source is None or source.mode not in LEA_TIME:
            return None
        return Instruction(0, 0, "pea", 0, source, cycles=LEA_TIME[source.mode] + 8)
    if op & 0xFB8 == 0x880:
        size = 4 if op & 0x40 else 2
        return Instruction(0, 0, "ext", size, None, Operand(DATA, size, register), cycles=4, sets=NZVC)
    if op & 0xB80 == 0x880:
        return _movem(d, op, mode, register)
    return None


def _status(d, mode, register, high):
    if high == 0:                                         # MOVE SR,ea
        destination = d.operand(mode, register, 2)
        if destination is None or destination.mode == ADDRESS or destination.mode > LONG:
            return None
        return Instruction(0, 0, "move from sr", 2, None, destination,
                           cycles=6 if destination.mode == DATA else 8 + read_time(destination), reads=ALL_FLAGS,
                           text=f"move sr,{destination.text()}")
    source = d.operand(mode, register, 2)
    if source is None or source.mode == ADDRESS:
        return None
    whole = high == 3
    return Instruction(0, 0, "move to sr" if whole else "move to ccr", 2, source, kind=SET_STATUS if whole else PLAIN,
                       cycles=12 + read_time(source), sets=ALL_FLAGS, text=f"move {source.text()},{'sr' if whole else 'ccr'}")


def _movem(d, op, mode, register):
    size, to_registers = 4 if op & 0x40 else 2, bool(op & 0x400)
    mask = d.next()
    memory = d.operand(mode, register, size)
    allowed = {AFTER, INDIRECT, OFFSET, INDEX, SHORT, LONG, PC_OFFSET, PC_INDEX} if to_registers else \
        {BEFORE, INDIRECT, OFFSET, INDEX, SHORT, LONG}
    if memory is None or memory.mode not in allowed:
        return None
    names = [f"D{i}" for i in range(8)] + [f"A{i}" for i in range(8)]
    if memory.mode == BEFORE:                             # the mask is turned round, and the last register comes first
        moved = [names[15 - i] for i in range(16) if mask >> i & 1]
    else:
        moved = [names[i] for i in range(16) if mask >> i & 1]
    cycles = MOVEM_TIME[memory.mode] + (4 if to_registers else 0) + len(moved) * 2 * size
    listed = "/".join(name.lower() for name in sorted(moved, key=names.index))
    text = f"movem.{SIZE_LETTER[size]} " + (f"{memory.text()},{listed}" if to_registers else f"{listed},{memory.text()}")
    return Instruction(0, 0, "movem to registers" if to_registers else "movem", size, memory if to_registers else None,
                       None if to_registers else memory, cycles=cycles, registers=moved, text=text)


def _group_4e(d, op, mode, register):
    if op & 0xF0 == 0x40:
        return Instruction(0, 0, "trap", kind=TRAP, count=op & 15, cycles=34, reads=ALL_FLAGS, text=f"trap #{op & 15}")
    if op & 0xF8 == 0x50:
        return Instruction(0, 0, "link", 0, Operand(ADDRESS, 4, register), Operand(IMMEDIATE, 2, value=sign(d.next(), 2)), cycles=16)
    if op & 0xF8 == 0x58:
        return Instruction(0, 0, "unlk", 0, Operand(ADDRESS, 4, register), cycles=12)
    if op & 0xF0 == 0x60:
        user, own = "usp", Operand(ADDRESS, 4, register).text()
        return Instruction(0, 0, "move from usp" if op & 8 else "move to usp", 0, Operand(ADDRESS, 4, register), cycles=4,
                           text=f"move {user},{own}" if op & 8 else f"move {own},{user}")
    if op == 0x4E70:
        return Instruction(0, 0, "reset", cycles=132)
    if op == 0x4E71:
        return Instruction(0, 0, "nop", cycles=4)
    if op == 0x4E72:
        value = d.next()
        return Instruction(0, 0, "stop", 0, Operand(IMMEDIATE, 2, value=value), kind=STOP, cycles=4, sets=ALL_FLAGS)
    if op == 0x4E73:
        return Instruction(0, 0, "rte", kind=RETURN_FROM_EXCEPTION, cycles=20)
    if op == 0x4E75:
        return Instruction(0, 0, "rts", kind=RETURN, cycles=16)
    if op == 0x4E77:
        return Instruction(0, 0, "rtr", kind=RETURN_WITH_FLAGS, cycles=20)
    if op & 0x80:
        is_jump = op & 0x40
        target = d.operand(mode, register, 4)
        if target is None or target.mode not in JMP_TIME:
            return None
        known = target.is_constant_address
        return Instruction(0, 0, "jmp" if is_jump else "jsr", 0, target,
                           kind=(JUMP if known else JUMP_COMPUTED) if is_jump else (CALL if known else CALL_COMPUTED),
                           target=target.value & 0xFFFFFF if known else None, cycles=JMP_TIME[target.mode] + (0 if is_jump else 8))
    return None


def _group_5(d, op, address, mode, register, high, size):
    if size:                                              # ADDQ, SUBQ
        destination = d.operand(mode, register, size)
        if destination is None or destination.mode > LONG or (destination.mode == ADDRESS and size == 1):
            return None
        name = "subq" if op & 0x100 else "addq"
        if destination.mode == ADDRESS:
            cycles = 8
        elif destination.mode == DATA:
            cycles = 8 if size == 4 else 4
        else:
            cycles = 12 if size == 4 else 8
        return Instruction(0, 0, name, size, Operand(IMMEDIATE, size, value=high or 8), destination,
                           cycles=cycles + read_time(destination), sets=0 if destination.mode == ADDRESS else ALL_FLAGS)
    condition = CONDITIONS[op >> 8 & 15]
    if mode == 1:                                         # DBcc
        target = address + 2 + sign(d.next(), 2)
        name = "dbra" if condition == "f" else f"db{condition}"
        return Instruction(0, 0, name, 0, Operand(DATA, 2, register), kind=LOOP, condition=condition, reads=CONDITION_READS[condition],
                           target=target, cycles=14 if condition == "f" else 12, taken_cycles=10, text=f"{name} d{register},${target:x}")
    destination = d.operand(mode, register, 1)
    if destination is None or destination.mode > LONG:
        return None
    return Instruction(0, 0, f"s{condition}", 0, None, destination, condition=condition, reads=CONDITION_READS[condition],
                       cycles=4 if destination.mode == DATA else 8 + read_time(destination))


def _branch(d, op, address):
    condition, offset = CONDITIONS[op >> 8 & 15], sign(op, 1)
    is_short = op & 0xFF
    target = address + 2 + (offset if is_short else sign(d.next(), 2))
    letter = "s" if is_short else "w"
    if condition == "t":
        return Instruction(0, 0, "bra", kind=JUMP, target=target, cycles=10, text=f"bra.{letter} ${target:x}")
    if condition == "f":
        return Instruction(0, 0, "bsr", kind=CALL, target=target, cycles=18, text=f"bsr.{letter} ${target:x}")
    return Instruction(0, 0, f"b{condition}", kind=JUMP_IF, target=target, condition=condition, reads=CONDITION_READS[condition],
                       cycles=8 if is_short else 12, taken_cycles=10, text=f"b{condition}.{letter} ${target:x}")


def _multiply_divide(d, op, mode, register, high, multiply):
    signed = bool(op & 0x100)
    source = d.operand(mode, register, 2)
    if source is None or source.mode == ADDRESS:
        return None
    name = ("mul" if multiply else "div") + ("s" if signed else "u")
    cycles = MULTIPLY_TIME if multiply else DIVIDE_SIGNED_TIME if signed else DIVIDE_UNSIGNED_TIME
    return Instruction(0, 0, name, 2, source, Operand(DATA, 4, high), cycles=cycles + read_time(source), sets=NZVC)


def _decimal(op, register, high, name):
    mode = BEFORE if op & 8 else DATA
    return Instruction(0, 0, name, 1, Operand(mode, 1, register), Operand(mode, 1, high), cycles=18 if op & 8 else 6, sets=ALL_FLAGS,
                       reads=X | Z)


def _exchange(op, mode, register, high):
    kind = op >> 3 & 0x1F
    if kind == 0x08:
        first, second = Operand(DATA, 4, high), Operand(DATA, 4, register)
    elif kind == 0x09:
        first, second = Operand(ADDRESS, 4, high), Operand(ADDRESS, 4, register)
    elif kind == 0x11:
        first, second = Operand(DATA, 4, high), Operand(ADDRESS, 4, register)
    else:
        return None
    return Instruction(0, 0, "exg", 0, first, second, cycles=6)


def _compare(d, op, mode, register, high, size):
    if not size:                                          # CMPA
        size = 4 if op & 0x100 else 2
        source = d.operand(mode, register, size)
        if source is None:
            return None
        return Instruction(0, 0, "cmpa", size, source, Operand(ADDRESS, 4, high), cycles=6 + read_time(source), sets=NZVC)
    if op & 0x100 and mode == 1:
        return Instruction(0, 0, "cmpm", size, Operand(AFTER, size, register), Operand(AFTER, size, high), cycles=20 if size == 4 else 12,
                           sets=NZVC)
    if op & 0x100:
        return _to_memory(d, mode, register, high, size, "eor", NZVC)
    source = d.operand(mode, register, size)
    if source is None or (source.mode == ADDRESS and size == 1):
        return None
    return Instruction(0, 0, "cmp", size, source, Operand(DATA, size, high), cycles=(6 if size == 4 else 4) + read_time(source), sets=NZVC)


def _to_memory(d, mode, register, high, size, name, sets):
    """Data register to an effective address."""
    destination = d.operand(mode, register, size)
    if destination is None or destination.mode == ADDRESS or destination.mode > LONG:
        return None
    if destination.mode == DATA:
        cycles = 8 if size == 4 else 4
    else:
        cycles = (12 if size == 4 else 8) + read_time(destination)
    return Instruction(0, 0, name, size, Operand(DATA, size, high), destination, cycles=cycles, sets=sets)


def _to_register(d, mode, register, high, size, name, sets):
    source = d.operand(mode, register, size)
    if source is None or (source.mode == ADDRESS and (size == 1 or name in ("and", "or"))):
        return None
    if size == 4:
        cycles = 8 if source.is_register or source.mode == IMMEDIATE else 6
    else:
        cycles = 4
    return Instruction(0, 0, name, size, source, Operand(DATA, size, high), cycles=cycles + read_time(source), sets=sets)


def _arithmetic(d, op, mode, register, high, size, name):
    if op & 0x100:
        return _to_memory(d, mode, register, high, size, name, NZVC) if mode > ADDRESS else None
    return _to_register(d, mode, register, high, size, name, NZVC)


def _add_subtract(d, op, mode, register, high, size, name):
    if not size:                                          # ADDA, SUBA
        size = 4 if op & 0x100 else 2
        source = d.operand(mode, register, size)
        if source is None:
            return None
        cycles = 8 if size == 2 or source.is_register or source.mode == IMMEDIATE else 6
        return Instruction(0, 0, name + "a", size, source, Operand(ADDRESS, 4, high), cycles=cycles + read_time(source))
    if op & 0x100 and mode < 2:                           # ADDX, SUBX
        way = BEFORE if mode else DATA
        cycles = (30 if size == 4 else 18) if mode else (8 if size == 4 else 4)
        return Instruction(0, 0, name + "x", size, Operand(way, size, register), Operand(way, size, high), cycles=cycles, sets=ALL_FLAGS,
                           reads=X | Z)
    if op & 0x100:
        return _to_memory(d, mode, register, high, size, name, ALL_FLAGS)
    return _to_register(d, mode, register, high, size, name, ALL_FLAGS)


def _shift(d, op, mode, register, high, size):
    names = ("asr", "asl", "lsr", "lsl", "roxr", "roxl", "ror", "rol")
    if not size:                                          # a word in memory, one bit
        if high > 3:
            return None
        name = names[high << 1 | op >> 8 & 1]
        destination = d.operand(mode, register, 2)
        if destination is None or destination.is_register or destination.mode > LONG:
            return None
        return _finish_shift(Instruction(0, 0, name, 2, None, destination, count=1, cycles=8 + read_time(destination)))
    name = names[(op >> 3 & 3) << 1 | op >> 8 & 1]
    destination = Operand(DATA, size, register)
    base = 8 if size == 4 else 6
    if op & 0x20:                                         # the count is in a register; its time is added while the program runs
        return _finish_shift(Instruction(0, 0, name, size, Operand(DATA, 4, high), destination, cycles=base))
    count = high or 8
    return _finish_shift(Instruction(0, 0, name, size, Operand(IMMEDIATE, 1, value=count), destination, count=count, cycles=base + 2 * count))


def _finish_shift(instruction):
    rotates, through_x = instruction.name in ("ror", "rol"), instruction.name in ("roxr", "roxl")
    instruction.sets = NZVC if rotates else ALL_FLAGS
    if through_x:
        instruction.reads = X
    elif not rotates and not instruction.count:
        instruction.reads = X                             # a count of 0 leaves X as it is
    return instruction
