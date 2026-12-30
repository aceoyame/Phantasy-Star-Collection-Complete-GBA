"""What each instruction of the 68000 does, as readable C.  The words in capitals are explained in m68k.h.

A comparison followed by a jump becomes one line:

    if (D0W > 0x0a) goto L_001240;              /* 001234  cmpi.w #$a,d0 | 001238  bhi.s $1240 */

Flags that another part of the program reads later are kept in FLAG_X, FLAG_N, FLAG_Z, FLAG_V and FLAG_C.
"""
from instructions import (ADDRESS, AFTER, BEFORE, C, DATA, IMMEDIATE, INDEX, INDIRECT, N, OFFSET, OPPOSITE, PC_INDEX, V, X, Z, sign)

LETTER = {1: "B", 2: "W", 4: "L"}
SHIFTS = {"asr", "asl", "lsr", "lsl", "roxr", "roxl", "ror", "rol"}
# what an instruction needs to know for a flag or condition: old value of the destination (a), source (b), result (r)
COMPARE_NEEDS = {**dict.fromkeys(("cs", "cc", "hi", "ls", "ge", "lt", "gt", "le", C, X), "ab"), **dict.fromkeys(("vc", "vs", V), "abr"),
                 **dict.fromkeys(("mi", "pl", N), "r"), **dict.fromkeys(("eq", "ne", Z), "ab")}
SUBTRACT_NEEDS = {**COMPARE_NEEDS, **dict.fromkeys(("eq", "ne", Z), "r")}
ADD_NEEDS = {**dict.fromkeys(("eq", "ne", "mi", "pl", N, Z), "r"), **dict.fromkeys(("cs", "cc", "hi", "ls", C, X), "br"),
             **dict.fromkeys(("ge", "lt", "gt", "le"), "ab"), **dict.fromkeys(("vc", "vs", V), "abr")}
RESULT_NEEDS = {**dict.fromkeys(("eq", "ne", "mi", "pl", "hi", "ls", "ge", "lt", "gt", "le", N, Z), "r"),
                **dict.fromkeys(("cs", "cc", "vs", "vc", C, V), "")}
SHIFT_NEEDS = {**dict.fromkeys(("eq", "ne", "mi", "pl", N, Z), "r"), **dict.fromkeys(("cs", "cc", C, X, V), "a")}
BIT_NEEDS = dict.fromkeys(("eq", "ne", Z), "r")

RESULT_ONLY = {"move", "moveq", "and", "andi", "or", "ori", "eor", "eori", "not", "clr", "tst", "ext", "swap", "tas", "mulu", "muls"}


def needs_of(instruction):
    """Which conditions an instruction can answer directly, and from what."""
    name = instruction.name
    if name in ("cmp", "cmpi", "cmpa", "cmpm"):
        return COMPARE_NEEDS
    if name in ("sub", "subi", "subq", "neg") and instruction.sets:
        return SUBTRACT_NEEDS
    if name in ("add", "addi", "addq") and instruction.sets:
        return ADD_NEEDS
    if name in RESULT_ONLY and instruction.sets & N and instruction.destination:
        return RESULT_NEEDS
    if name in SHIFTS and instruction.count and name not in ("roxr", "roxl"):
        return SHIFT_NEEDS
    if name in ("btst", "bchg", "bclr", "bset"):
        return BIT_NEEDS
    return {}


def changed_registers(instruction):
    """The registers that are different after this instruction, or None: all of them may be."""
    changed = set()
    for operand in (instruction.source, instruction.destination):
        if operand and operand.mode in (AFTER, BEFORE):
            changed.add(f"A{operand.register}")
    name, destination = instruction.name, instruction.destination
    if name == "exg":
        changed |= instruction.source.registers() | destination.registers()
    elif name == "movem to registers":
        changed |= set(instruction.registers)
    elif name in ("link", "unlk"):
        changed |= instruction.source.registers() | {"A7"}
    elif name == "pea":
        changed.add("A7")
    elif name == "move from usp":
        changed |= instruction.source.registers()
    elif instruction.kind == "loop":
        changed |= instruction.source.registers()
    elif destination and destination.is_register and name not in ("cmp", "cmpi", "cmpa", "cmpm", "tst", "btst"):
        changed |= destination.registers()
    return changed


def constant(value, size=4):
    """Small numbers are written as decimals, others as hexadecimals."""
    value &= (1 << 8 * size) - 1
    return str(value) if value < 10 else f"0x{value:x}"


def signed(expression, size):
    if expression.isdigit() or expression.startswith("0x"):
        return str(sign(int(expression, 0), size))
    if expression[0] == "(" or expression.replace("_", "").isalnum() or expression.endswith(")") and expression[0] == "R":
        return f"(s{8 * size}){expression}"
    return f"(s{8 * size})({expression})"


def in_brackets(expression):
    simple = expression.replace("_", "").isalnum() or (expression[0] == "(" and expression.endswith(")")) or \
        (expression[0] == "R" and expression[2:3] == "(" and expression.count("(") == 1)
    return expression if simple else f"({expression})"


def address_of(operand):
    """The address as a C expression."""
    register = f"A{operand.register}"
    if operand.mode in (INDIRECT, AFTER, BEFORE):
        return register
    index = operand.index
    if index and not operand.index_is_long:
        index = f"(s16){index}W" if index[0] == "D" else f"(s16){index}"
    if operand.mode in (OFFSET, INDEX):
        text = f"{register} + {index}" if index else register
        if operand.value:
            text += f" {'-' if operand.value < 0 else '+'} {constant(abs(operand.value))}"
        return text
    if operand.mode == PC_INDEX:
        return f"0x{operand.value:x} + {index}"
    return f"0x{operand.value & 0xFFFFFF:x}"


def exact_address(operand):
    """The same for LEA and PEA, where the upper eight bits count."""
    return f"0x{operand.value:x}" if operand.is_constant_address else address_of(operand)


def value_of(operand):
    size = operand.size
    if operand.mode == DATA:
        return f"D{operand.register}" + {1: "B", 2: "W", 4: ""}[size]
    if operand.mode == ADDRESS:
        return f"A{operand.register}" if size == 4 else f"(u16)A{operand.register}"
    if operand.mode == IMMEDIATE:
        return constant(operand.value, size)
    return f"R{LETTER[size]}({address_of(operand)})"


def store(operand, expression):
    if operand.is_register:
        return f"{value_of(operand)} = {expression};"
    return f"W{LETTER[operand.size]}({address_of(operand)}, {expression});"


class Values:
    """The numbers a, b and r of an instruction that later conditions ask for, as C expressions."""

    def __init__(self, instruction, a="", b="", r="", size=0):
        self.instruction, self.a, self.b, self.r, self.size = instruction, a, b, r, size or instruction.size

    def condition(self, name):
        """A condition of the 68000 as a C expression."""
        size = self.size
        if self.instruction.name in ("btst", "bchg", "bclr", "bset"):
            return f"!{in_brackets(self.r)}" if name == "eq" else self.r
        needs = needs_of(self.instruction)
        if needs is COMPARE_NEEDS or needs is SUBTRACT_NEEDS:
            return self._after_subtraction(name, size)
        if needs is ADD_NEEDS:
            return self._after_addition(name, size)
        if needs is SHIFT_NEEDS and name in ("cs", "cc"):
            return f"{'!' if name == 'cc' else ''}({self.carry_of_shift()})"
        return self._after_result(name, size)

    def _after_subtraction(self, name, size):
        a, b, r = self.a, self.b, self.r
        if name in ("eq", "ne"):
            sign_ = "==" if name == "eq" else "!="
            return f"{r} {sign_} 0" if needs_of(self.instruction) is SUBTRACT_NEEDS else f"{a} {sign_} {b}"
        if name in ("mi", "pl"):
            return f"{signed(r, size)} {'<' if name == 'mi' else '>='} 0"
        unsigned = {"cs": "<", "cc": ">=", "hi": ">", "ls": "<="}
        if name in unsigned:
            return f"{a} {unsigned[name]} {b}"
        if name in ("vs", "vc"):
            return f"{'!' if name == 'vc' else ''}OVERFLOW_SUB{LETTER[size]}({a}, {b}, {r})"
        return f"{signed(a, size)} { {'ge': '>=', 'lt': '<', 'gt': '>', 'le': '<='}[name]} {signed(b, size)}"

    def _after_addition(self, name, size):
        a, b, r = self.a, self.b, self.r
        if name in ("eq", "ne"):
            return f"{r} {'==' if name == 'eq' else '!='} 0"
        if name in ("mi", "pl"):
            return f"{signed(r, size)} {'<' if name == 'mi' else '>='} 0"
        if name in ("cs", "cc"):
            return f"{r} {'<' if name == 'cs' else '>='} {b}"
        if name == "hi":
            return f"{r} >= {b} && {r} != 0"
        if name == "ls":
            return f"{r} < {b} || {r} == 0"
        if name in ("vs", "vc"):
            return f"{'!' if name == 'vc' else ''}OVERFLOW_ADD{LETTER[size]}({a}, {b}, {r})"
        wide = "(s64)" if size == 4 else ""
        return f"{wide}{signed(a, size)} + {signed(b, size)} { {'ge': '>=', 'lt': '<', 'gt': '>', 'le': '<='}[name]} 0"

    def _after_result(self, name, size):
        r = self.r
        if name in ("cs", "vs"):
            return "0"
        if name in ("cc", "vc"):
            return "1"
        if name in ("eq", "ls"):
            return f"{r} == 0"
        if name in ("ne", "hi"):
            return f"{r} != 0"
        return f"{signed(r, size)} { {'mi': '<', 'lt': '<', 'pl': '>=', 'ge': '>=', 'gt': '>', 'le': '<='}[name]} 0"

    def carry_of_shift(self):
        """The last bit that fell out, as a number that is 0 or not."""
        name, count, bits = self.instruction.name, self.instruction.count, 8 * self.instruction.size
        if name in ("asl", "lsl", "rol"):
            bit = bits - count
        else:
            bit = count - 1
        if name == "asr" and bit >= bits:
            bit = bits - 1
        return f"{self.a} & 0x{1 << bit:x}" if 0 <= bit < bits else "0"

    def flag(self, flag):
        """The value of a flag, 0 or 1."""
        name = {N: "mi", Z: "eq", V: "vs", C: "cs", X: "cs"}[flag]
        if needs_of(self.instruction) is SHIFT_NEEDS and flag in (C, X):
            return f"({self.carry_of_shift()}) != 0"
        if needs_of(self.instruction) is SHIFT_NEEDS and flag == V:
            count = self.instruction.count
            return f"OVERFLOW_ASL{LETTER[self.instruction.size]}({self.a}, {count})" if self.instruction.name == "asl" else "0"
        return self.condition(name)


FLAG_NAMES = ((X, "FLAG_X"), (N, "FLAG_N"), (Z, "FLAG_Z"), (V, "FLAG_V"), (C, "FLAG_C"))


class Instructions:
    """Writes the instructions of one block."""

    def __init__(self):
        self.lines = []                # of the instruction at hand
        self.temporaries = 0

    def temporary(self, name, size, expression):
        self.temporaries += 1
        name = f"{name}{self.temporaries}"
        self.lines.append(f"u{8 * size} {name} = {expression};")
        return name

    def add(self, line):
        self.lines.append(line)

    def before(self, operand):
        if operand and operand.mode == BEFORE:
            self.add(f"A{operand.register} -= {operand.step};")

    def after(self, operand, overwritten=""):
        """(An)+, unless the instruction overwrites the register anyway."""
        if operand and operand.mode == AFTER and f"A{operand.register}" != overwritten:
            self.add(f"A{operand.register} += {operand.step};")

    def write(self, instruction, asked, needed, changed_later, only_use):
        """The C lines of an instruction.

        asked           conditions that later instructions of the block want from it
        needed          flags that have to be stored
        changed_later   registers that change between this instruction and the last one that asks
        only_use        exactly one condition is asked, by the very next instruction
        Returns (lines, Values).
        """
        self.lines = []
        name = instruction.name
        method = getattr(self, "_" + name.replace(" ", "_"), None)
        wanted = set()
        for what in list(asked) + [flag for flag, _ in FLAG_NAMES if needed & flag]:
            wanted |= set(needs_of(instruction).get(what, ""))
        if method:
            values = method(instruction, wanted, changed_later, needed)
        elif name in ("add", "sub", "addi", "subi", "addq", "subq", "adda", "suba"):
            values = self._add_or_subtract(instruction, wanted, changed_later)
        elif name in ("cmp", "cmpi", "cmpa", "cmpm"):
            values = self._compare(instruction, wanted, changed_later, only_use and not needed)
        elif name in ("and", "andi", "or", "ori", "eor", "eori"):
            values = self._logic(instruction, wanted, changed_later)
        elif name in SHIFTS:
            values = self._shift(instruction, wanted, changed_later, needed)
        elif name in ("btst", "bchg", "bclr", "bset"):
            values = self._bit(instruction, wanted, changed_later, only_use and not needed)
        elif name.startswith("s") and instruction.condition:
            raise ValueError("a condition needs its Values")
        else:
            raise ValueError(f"no C for {instruction.text}")
        if needs_of(instruction):
            self.store_flags(values, needed)
        return self.lines, values

    def store_flags(self, values, needed):
        for flag, name in FLAG_NAMES:
            if needed & flag:
                self.add(f"{name} = {values.flag(flag)};")

    def keep(self, expression, operand, wanted, changed_later, letter):
        """An operand that is needed later stays an expression if nothing can change it, else it gets a name."""
        if not wanted or operand.mode == IMMEDIATE:
            return expression
        if operand.is_register and not operand.registers() & changed_later:
            return expression
        return self.temporary(letter, operand.size, expression)

    # ---- moving ----

    def _move(self, i, wanted, changed_later, needed):
        source, destination = i.source, i.destination
        self.before(source)
        expression = r = value_of(source)
        steps = destination.mode in (BEFORE, AFTER)
        clash = destination.is_memory and source.registers() & destination.registers() and (steps or source.mode == AFTER)
        stays = source.mode == IMMEDIATE or (source.is_register and not source.registers() & changed_later)
        if clash or (wanted and not stays and (destination.is_memory or destination.registers() & changed_later)):
            expression = r = self.temporary("r", i.size, expression)
            self.after(source)
        elif destination.is_register:
            r = value_of(destination)
        self.before(destination)
        self.add(store(destination, expression))
        if expression == value_of(source):
            self.after(source)
        self.after(destination)
        return Values(i, r=r)

    def _movea(self, i, wanted, changed_later, needed):
        source, register = i.source, f"A{i.destination.register}"
        self.before(source)
        self.add(f"{register} = {value_of(source) if i.size == 4 else signed(value_of(source), 2)};")
        self.after(source, overwritten=register)

    def _moveq(self, i, wanted, changed_later, needed):
        self.add(store(i.destination, value_of(i.source)))
        return Values(i, r=value_of(i.source), size=4)

    def _movem(self, i, wanted, changed_later, needed):
        """Registers to memory."""
        memory, size = i.destination, i.size
        if memory.mode == BEFORE:
            register = f"A{memory.register}"
            own = self.temporary("own", 4, register) if register in i.registers else ""
            push = {4: "PUSH_L", 2: "PUSH_W"}[size]
            if register == "A7":
                self.add(" ".join(f"{push}({own if name == register else name});" for name in i.registers))
                return
            for name in i.registers:
                self.add(f"{register} -= {size}; W{LETTER[size]}({register}, {own if name == register else name});")
            return
        at = self.temporary("at", 4, address_of(memory)) if len(i.registers) > 1 and memory.mode == INDEX else address_of(memory)
        for number, name in enumerate(i.registers):
            offset = f" + {size * number}" if number else ""
            self.add(f"W{LETTER[size]}({self.shifted(at, size * number) or at + offset}, {name});")

    @staticmethod
    def shifted(address, step):
        """A constant address plus a number."""
        return f"0x{int(address, 16) + step:x}" if address.startswith("0x") and "+" not in address else ""

    def _movem_to_registers(self, i, wanted, changed_later, needed):
        memory, size = i.source, i.size
        if memory.mode == AFTER and memory.register == 7 and size == 4:
            self.add(" ".join("SP += 4;" if name == "A7" else f"{name} = POP_L();" for name in i.registers))
            return
        read = "RL({})" if size == 4 else "(s16)RW({})"
        if memory.mode == AFTER:
            register = f"A{memory.register}"
            for name in i.registers:
                self.add(f"{name + ' = ' + read.format(register) + '; ' if name != register else ''}{register} += {size};")
            return
        at = address_of(memory)
        if memory.registers() & set(i.registers) and len(i.registers) > 1:
            at = self.temporary("at", 4, at)
        for number, name in enumerate(i.registers):
            address = self.shifted(at, size * number) or (f"{at} + {size * number}" if number else at)
            self.add(f"{name} = {read.format(address)};")

    def _movep(self, i, wanted, changed_later, needed):
        """Every second byte of memory."""
        if i.source.mode == DATA:
            self.add(f"MOVEP_TO_MEMORY_{LETTER[i.size]}({address_of(i.destination)}, {value_of(i.source)});")
        else:
            self.add(store(i.destination, f"MOVEP_FROM_MEMORY_{LETTER[i.size]}({address_of(i.source)})"))

    def _lea(self, i, wanted, changed_later, needed):
        register, operand = f"A{i.destination.register}", i.source
        if operand.mode == OFFSET and f"A{operand.register}" == register:
            self.add(f"{register} {'-' if operand.value < 0 else '+'}= {constant(abs(operand.value))};")
        else:
            self.add(f"{register} = {exact_address(operand)};")

    def _pea(self, i, wanted, changed_later, needed):
        self.add(f"PUSH_L({exact_address(i.source)});")

    def _exg(self, i, wanted, changed_later, needed):
        self.add(f"EXCHANGE({value_of(i.source)}, {value_of(i.destination)});")

    def _swap(self, i, wanted, changed_later, needed):
        register = value_of(i.destination)
        self.add(f"{register} = {register} << 16 | {register} >> 16;")
        return self.result(i, wanted, changed_later, 4)

    def _ext(self, i, wanted, changed_later, needed):
        register = f"D{i.destination.register}"
        self.add(f"{register}W = (s8){register}B;" if i.size == 2 else f"{register} = (s16){register}W;")
        return self.result(i, wanted, changed_later)

    def _link(self, i, wanted, changed_later, needed):
        register = value_of(i.source)
        self.add(f"PUSH_L({register}); {register} = SP; SP += {i.destination.value};")

    def _unlk(self, i, wanted, changed_later, needed):
        register = value_of(i.source)
        self.add(f"SP = {register}; {register} = POP_L();")

    def result(self, i, wanted, changed_later, size=0):
        """Values of an instruction whose result is in a register."""
        expression = value_of(i.destination)
        if wanted and i.destination.registers() & changed_later:
            expression = self.temporary("r", size or i.size, expression)
        return Values(i, r=expression, size=size)

    # ---- arithmetic ----

    def _change(self, i, expression, wanted, changed_later):
        """Writes the new value of the destination.  Returns the expression for the result."""
        destination = i.destination
        if destination.is_register:
            self.add(store(destination, expression))
            return self.result(i, wanted, changed_later).r
        if "r" in wanted:
            expression = self.temporary("r", i.size, expression)
        self.add(store(destination, expression))
        return expression

    def _add_or_subtract(self, i, wanted, changed_later):
        source, destination, sign_ = i.source, i.destination, "+" if i.name.startswith("add") else "-"
        self.before(source)
        self.before(destination)
        if destination.mode == ADDRESS:
            amount = value_of(source) if i.size == 4 or source.mode == IMMEDIATE else signed(value_of(source), 2)
            if source.mode == IMMEDIATE and i.size == 2:
                amount = constant(sign(source.value, 2)) if i.name[3:] != "q" else constant(source.value)
            register = f"A{destination.register}"
            late = source.mode == AFTER and f"A{source.register}" == register
            if late:
                amount = self.temporary("value", 4, amount)
                self.after(source)
            self.add(f"{register} {sign_}= {amount};")
            if not late:
                self.after(source)
            return Values(i)
        a = value_of(destination)
        if "a" in wanted:
            a = self.temporary("a", i.size, a)
        itself = source.is_register and source.registers() & destination.registers()
        b = value_of(source)
        if "b" in wanted and (itself or source.is_memory or source.registers() & changed_later):
            b = self.temporary("b", i.size, b)
        if destination.is_register and a == value_of(destination) and not (itself and "b" not in wanted):
            self.add(f"{a} {sign_}= {b};")
            r = self.result(i, wanted & {"r"}, changed_later).r
        else:
            r = self._change(i, f"{a} {sign_} {in_brackets(b)}", wanted, changed_later)
        self.after(source)
        self.after(destination)
        return Values(i, a, b, r)

    def _neg(self, i, wanted, changed_later, needed):
        self.before(i.destination)
        b = value_of(i.destination)
        if "b" in wanted:
            b = self.temporary("b", i.size, b)
        r = self._change(i, f"-{b}", wanted, changed_later)
        self.after(i.destination)
        return Values(i, "0", b, r)

    def _compare(self, i, wanted, changed_later, only_use):
        source, destination = i.source, i.destination
        size = 4 if i.name == "cmpa" else i.size
        b = value_of(source)
        self.before(source)
        self.before(destination)
        has_steps = AFTER in (source.mode, destination.mode)
        if i.name == "cmpa" and i.size == 2:
            b = constant(sign(source.value, 2)) if source.mode == IMMEDIATE else f"(u32)(s16){in_brackets(b)}"
        a = value_of(destination)
        if (source.is_memory and (has_steps or not only_use)) or (source.is_register and source.registers() & changed_later):
            b = self.temporary("b", size, b)
        self.after(source)
        if (destination.is_memory and (has_steps or not only_use)) or (destination.is_register and destination.registers() & changed_later):
            a = self.temporary("a", size, a)
        self.after(destination)
        return Values(i, a, b, f"({a} - {b})" if size == 4 else f"(u{8 * size})({a} - {b})", size)

    def _tst(self, i, wanted, changed_later, needed):
        operand = i.destination
        self.before(operand)
        r = value_of(operand)
        if operand.is_memory:
            r = self.temporary("r", i.size, r) if wanted else r
            if not wanted:
                self.add(f"(void){r};")
        elif wanted and operand.registers() & changed_later:
            r = self.temporary("r", i.size, r)
        self.after(operand)
        return Values(i, r=r)

    def _logic(self, i, wanted, changed_later):
        source, destination = i.source, i.destination
        sign_ = {"and": "&", "or": "|", "eor": "^"}[i.name.removesuffix("i")]
        if destination is None:                           # the flags themselves
            self.add(f"SET_FLAGS(GET_STATUS() {sign_} {value_of(source)});")
            return None
        self.before(source)
        self.before(destination)
        b = value_of(source)
        if destination.is_register:
            self.add(f"{value_of(destination)} {sign_}= {b};")
            r = self.result(i, wanted, changed_later).r
        else:
            r = self._change(i, f"{value_of(destination)} {sign_} {in_brackets(b)}", wanted, changed_later)
        self.after(source)
        self.after(destination)
        return Values(i, r=r)

    def _not(self, i, wanted, changed_later, needed):
        self.before(i.destination)
        r = self._change(i, f"~{value_of(i.destination)}", wanted, changed_later)
        self.after(i.destination)
        return Values(i, r=r)

    def _clr(self, i, wanted, changed_later, needed):
        self.before(i.destination)
        self.add(store(i.destination, "0"))
        self.after(i.destination)
        return Values(i, r="0")

    def _tas(self, i, wanted, changed_later, needed):
        self.before(i.destination)
        r = self.temporary("r", 1, value_of(i.destination))
        self.add(store(i.destination, f"{r} | 0x80"))
        self.after(i.destination)
        return Values(i, r=r)

    def _multiply(self, i, wanted, changed_later, expression):
        self.before(i.source)
        self.add(f"{value_of(i.destination)} = {expression};")
        self.after(i.source)
        return self.result(i, wanted, changed_later, 4)

    def _mulu(self, i, wanted, changed_later, needed):
        register = f"D{i.destination.register}W"
        return self._multiply(i, wanted, changed_later, f"(u32){register} * {value_of(i.source)}")

    def _muls(self, i, wanted, changed_later, needed):
        register = f"D{i.destination.register}W"
        return self._multiply(i, wanted, changed_later, f"(s16){register} * {signed(value_of(i.source), 2)}")

    def _divide(self, i, needed, name):
        self.before(i.source)
        register = value_of(i.destination)
        self.add(f"{register} = {name}({register}, {value_of(i.source)}, 0x{needed:x});")
        self.after(i.source)

    def _divu(self, i, wanted, changed_later, needed):
        self._divide(i, needed, "DIVIDE_UNSIGNED")

    def _divs(self, i, wanted, changed_later, needed):
        self._divide(i, needed, "DIVIDE_SIGNED")

    def _with_x(self, i, name):
        """Arithmetic with the X flag; the functions in m68k.h keep all flags."""
        self.before(i.source)
        amount = value_of(i.source)
        if i.source.is_memory and i.source.register == i.destination.register:
            amount = self.temporary("b", i.size, amount)
        self.before(i.destination)
        self.add(store(i.destination, f"{name}({value_of(i.destination)}, {amount})"))

    def _addx(self, i, wanted, changed_later, needed):
        self._with_x(i, f"ADDX_{LETTER[i.size]}")

    def _subx(self, i, wanted, changed_later, needed):
        self._with_x(i, f"SUBX_{LETTER[i.size]}")

    def _abcd(self, i, wanted, changed_later, needed):
        self._with_x(i, "ADD_DECIMAL")

    def _sbcd(self, i, wanted, changed_later, needed):
        self._with_x(i, "SUBTRACT_DECIMAL")

    def _negx(self, i, wanted, changed_later, needed):
        self.before(i.destination)
        self.add(store(i.destination, f"SUBX_{LETTER[i.size]}(0, {value_of(i.destination)})"))
        self.after(i.destination)

    def _nbcd(self, i, wanted, changed_later, needed):
        self.before(i.destination)
        self.add(store(i.destination, f"NEGATE_DECIMAL({value_of(i.destination)})"))
        self.after(i.destination)

    # ---- bits ----

    def _bit(self, i, wanted, changed_later, only_use):
        source, destination, name = i.source, i.destination, i.name
        self.before(destination)
        bits = 8 * destination.size
        if source.mode == IMMEDIATE:
            mask = f"0x{1 << source.value:x}"
        else:
            mask = f"(1u << ({value_of(source)} & {bits - 1}))"
            if wanted and source.registers() & (changed_later | (destination.registers() if name != "btst" else set())):
                mask = self.temporary("bit", 4, mask)
        value = value_of(destination)
        if name == "btst":
            if wanted and (destination.is_memory and (not only_use or destination.mode == AFTER)
                           or destination.registers() & changed_later):
                value = self.temporary("r", destination.size, value)
            elif destination.is_memory and not wanted:
                self.add(f"(void){value};")
        else:
            change = {"bchg": f"^ {mask}", "bset": f"| {mask}", "bclr": f"& ~{mask}"}[name]
            if wanted:
                value = self.temporary("r", destination.size, value)
            if destination.is_register and not wanted:
                self.add(f"{value} {change[0]}= {change[2:]};")
            else:
                self.add(store(destination, f"{value} {change}"))
        self.after(destination)
        return Values(i, r=f"({value} & {mask})")

    # ---- shifts ----

    def _shift(self, i, wanted, changed_later, needed):
        name, size, destination = i.name, i.size, i.destination
        self.before(destination)
        if not i.count or name in ("roxr", "roxl"):       # the count is in a register, or X takes part: functions in m68k.h
            count = str(i.count) if i.count else f"{value_of(i.source)} & 63"
            function = f"{name.upper()}_{LETTER[size]}"
            self.add(store(destination, f"{function}({value_of(destination)}, {count}, 0x{needed:x})"))
            self.after(destination)
            return None
        a, count, bits = value_of(destination), i.count, 8 * size
        if "a" in wanted:
            a = self.temporary("a", size, a)
        if name == "asr":
            expression = f"{signed(a, size)} >> {min(count, bits - 1)}"
        elif name == "lsr":
            expression = f"{a} >> {count}" if count < bits else "0"
        elif name in ("asl", "lsl"):
            expression = f"{a} << {count}" if count < bits else "0"
        else:
            left = count % bits if name == "rol" else -count % bits
            expression = f"{a} << {left} | {a} >> {bits - left}" if left else a
        if destination.is_register and a == value_of(destination) and name in ("lsr", "lsl", "asl") and count < bits:
            self.add(f"{a} {'>>' if name == 'lsr' else '<<'}= {count};")
            r = self.result(i, wanted, changed_later).r
        else:
            r = self._change(i, expression, wanted, changed_later)
        self.after(destination)
        return Values(i, a=a, r=r)

    # ---- the rest ----

    def _nop(self, i, wanted, changed_later, needed):
        pass

    def _reset(self, i, wanted, changed_later, needed):
        pass

    def _move_from_sr(self, i, wanted, changed_later, needed):
        self.before(i.destination)
        self.add(store(i.destination, "GET_STATUS()"))
        self.after(i.destination)

    def _move_to_ccr(self, i, wanted, changed_later, needed):
        self.before(i.source)
        self.add(f"SET_FLAGS({value_of(i.source)});")
        self.after(i.source)

    def _move_to_usp(self, i, wanted, changed_later, needed):
        self.add(f"USER_STACK = {value_of(i.source)};")

    def _move_from_usp(self, i, wanted, changed_later, needed):
        self.add(f"{value_of(i.source)} = USER_STACK;")


def opposite(condition):
    return OPPOSITE[condition]


FLAG_CONDITIONS = {
    "t": "1", "f": "0", "hi": "!FLAG_C && !FLAG_Z", "ls": "FLAG_C || FLAG_Z", "cc": "!FLAG_C", "cs": "FLAG_C", "ne": "!FLAG_Z", "eq": "FLAG_Z",
    "vc": "!FLAG_V", "vs": "FLAG_V", "pl": "!FLAG_N", "mi": "FLAG_N", "ge": "FLAG_N == FLAG_V", "lt": "FLAG_N != FLAG_V",
    "gt": "FLAG_N == FLAG_V && !FLAG_Z", "le": "FLAG_N != FLAG_V || FLAG_Z",
}
