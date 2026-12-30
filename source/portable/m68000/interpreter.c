/* interpreter.c - runs one instruction of the 68000, for the places that translate.py has not seen: code that the program writes
 * into the RAM, and computed jumps to unknown addresses.  It is short, not fast. */
#include "m68k.h"

unsigned long m68k_interpreted;

/* ---- operands -------------------------------------------------------------------------------------------------------------- */

enum Mode { DATA, ADDRESS, INDIRECT, AFTER, BEFORE, OFFSET, INDEX, OTHERS, SHORT, LONG, PC_OFFSET, PC_INDEX, IMMEDIATE };

struct Operand {
    enum Mode mode;                           /* DATA, ADDRESS or IMMEDIATE; anything else is memory */
    int size, number;                         /* number of the register */
    u32 address, value;
};

static u32 mask_of(int size)
{
    return size == 4 ? 0xFFFFFFFFu : (1u << 8 * size) - 1;
}

static u32 extended(u32 value, int size)
{
    return size == 1 ? (u32)(s8)value : size == 2 ? (u32)(s16)value : value;
}

static u32 read_memory(u32 address, int size)
{
    return size == 1 ? RB(address) : size == 2 ? RW(address) : RL(address);
}

static void write_memory(u32 address, int size, u32 value)
{
    if (size == 1)
        WB(address, value);
    else if (size == 2)
        WW(address, value);
    else
        WL(address, value);
}

static u32 next_word(void)
{
    u32 word = RW(m68k.pc);

    m68k.pc += 2;
    m68k_left -= 4;
    return word;
}

static u32 next_constant(int size)
{
    u32 word = next_word();

    return size == 4 ? word << 16 | next_word() : word & mask_of(size);
}

static u32 indexed(u32 base)
{
    u32 extension = next_word(), number = extension >> 12 & 7;
    u32 index = extension & 0x8000 ? m68k.a[number] : m68k.d[number].all;

    return base + (extension & 0x800 ? index : (u32)(s16)index) + (u32)(s8)extension;
}

/* Finds the operand and does the steps of (An)+ and -(An). */
static struct Operand operand(int mode, int number, int size)
{
    struct Operand o = { mode == OTHERS ? SHORT + number : mode, size, number, 0, 0 };
    int step = size == 1 && number == 7 ? 2 : size;

    if (o.mode != DATA && o.mode != ADDRESS)
        m68k_left -= size == 4 ? 8 : 4;
    switch (o.mode) {
    case INDIRECT:
        o.address = m68k.a[number];
        break;
    case AFTER:
        o.address = m68k.a[number];
        m68k.a[number] += step;
        break;
    case BEFORE:
        o.address = m68k.a[number] -= step;
        break;
    case OFFSET:
        o.address = m68k.a[number] + (s16)next_word();
        break;
    case INDEX:
        o.address = indexed(m68k.a[number]);
        break;
    case SHORT:
        o.address = (s16)next_word();
        break;
    case LONG:
        o.address = next_constant(4);
        break;
    case PC_OFFSET:
        o.address = m68k.pc;
        o.address += (s16)next_word();
        break;
    case PC_INDEX:
        o.address = indexed(m68k.pc);
        break;
    case IMMEDIATE:
        o.value = next_constant(size);
        break;
    default:
        break;
    }
    return o;
}

static struct Operand operand_of(u32 op, int size)
{
    return operand(op >> 3 & 7, op & 7, size);
}

static u32 get(const struct Operand *o)
{
    if (o->mode == DATA)
        return m68k.d[o->number].all & mask_of(o->size);
    if (o->mode == ADDRESS)
        return m68k.a[o->number] & mask_of(o->size);
    return o->mode == IMMEDIATE ? o->value : read_memory(o->address, o->size);
}

static void put(const struct Operand *o, u32 value)
{
    if (o->mode == DATA)
        m68k.d[o->number].all = (m68k.d[o->number].all & ~mask_of(o->size)) | (value & mask_of(o->size));
    else if (o->mode == ADDRESS)
        m68k.a[o->number] = extended(value, o->size);
    else
        write_memory(o->address, o->size, value);
}

/* ---- flags -------------------------------------------------------------------------------------------------------------------- */

static void flags_of_result(u32 r, int size)
{
    r &= mask_of(size);
    FLAG_N = r >> (8 * size - 1);
    FLAG_Z = r == 0;
    FLAG_V = FLAG_C = 0;
}

static u32 add(u32 a, u32 b, int size)
{
    FLAG_X = 0;
    FLAG_Z = 1;
    return add_with_x(a, b, 8 * size);
}

static u32 subtract(u32 a, u32 b, int size)
{
    FLAG_X = 0;
    FLAG_Z = 1;
    return subtract_with_x(a, b, 8 * size);
}

static void compare(u32 a, u32 b, int size)
{
    u8 x = FLAG_X;

    subtract(a, b, size);
    FLAG_X = x;
}

static int is_true(int condition)
{
    switch (condition) {
    case 0: return 1;
    case 1: return 0;
    case 2: return !FLAG_C && !FLAG_Z;
    case 3: return FLAG_C || FLAG_Z;
    case 4: return !FLAG_C;
    case 5: return FLAG_C;
    case 6: return !FLAG_Z;
    case 7: return FLAG_Z;
    case 8: return !FLAG_V;
    case 9: return FLAG_V;
    case 10: return !FLAG_N;
    case 11: return FLAG_N;
    case 12: return FLAG_N == FLAG_V;
    case 13: return FLAG_N != FLAG_V;
    case 14: return FLAG_N == FLAG_V && !FLAG_Z;
    default: return FLAG_N != FLAG_V || FLAG_Z;
    }
}

/* ---- the instructions, by their first four bits ---------------------------------------------------------------------------------- */

static void unknown(void)
{
    m68k.pc = m68k_unknown_instruction(m68k.pc - 2);
}

static void change_bit(u32 op, u32 bit)
{
    struct Operand o = operand_of(op, (op >> 3 & 7) == DATA ? 4 : 1);
    u32 mask = 1u << (bit & (8 * o.size - 1)), value = get(&o);

    FLAG_Z = !(value & mask);
    if (op >> 6 & 3)
        put(&o, (op >> 6 & 3) == 1 ? value ^ mask : (op >> 6 & 3) == 2 ? value & ~mask : value | mask);
}

static void move_every_second_byte(u32 op)
{
    union M68kData *data = &m68k.d[op >> 9 & 7];
    u32 address = m68k.a[op & 7] + (s16)next_word();

    switch (op >> 6 & 3) {
    case 0: data->half.low = MOVEP_FROM_MEMORY_W(address); break;
    case 1: data->all = MOVEP_FROM_MEMORY_L(address); break;
    case 2: MOVEP_TO_MEMORY_W(address, data->half.low); break;
    default: MOVEP_TO_MEMORY_L(address, data->all);
    }
}

static void group_0(u32 op)
{
    int size = 1 << (op >> 6 & 3), what = op >> 9 & 7;

    if ((op & 0x138) == 0x108) {
        move_every_second_byte(op);
        return;
    }
    if (op & 0x100) {
        change_bit(op, m68k.d[what].all);
        return;
    }
    if (what == 4) {
        change_bit(op, next_word());
        return;
    }
    if (size == 8 || what == 7) {
        unknown();
        return;
    }
    u32 b = next_constant(size);
    if ((op & 0x3F) == 0x3C) {                            /* to the flags or the whole status register */
        u32 status = m68k_status();
        status = what == 0 ? status | b : what == 1 ? status & (size == 1 ? b | 0xFF00 : b) : status ^ b;
        if (size == 1)
            SET_FLAGS(status);
        else
            m68k_set_status(status);
        return;
    }
    struct Operand o = operand_of(op, size);
    u32 a = get(&o), r;
    switch (what) {
    case 0: r = a | b; break;
    case 1: r = a & b; break;
    case 2: put(&o, subtract(a, b, size)); return;
    case 3: put(&o, add(a, b, size)); return;
    case 5: r = a ^ b; break;
    default: compare(a, b, size); return;
    }
    flags_of_result(r, size);
    put(&o, r);
}

static void move(u32 op, int size)
{
    struct Operand from = operand_of(op, size);
    u32 value = get(&from);
    struct Operand to = operand(op >> 6 & 7, op >> 9 & 7, size);

    if (to.mode != ADDRESS)
        flags_of_result(value, size);
    put(&to, value);
}

static void move_many(u32 op)
{
    int size = op & 0x40 ? 4 : 2, to_registers = op & 0x400, mode = op >> 3 & 7, number = op & 7;
    u32 mask = next_word(), address;

    m68k_left -= 8;
    if (mode == BEFORE) {
        u32 *a = &m68k.a[number], own = *a;
        for (int i = 0; i < 16; i++)
            if (mask >> i & 1) {
                int which = 15 - i;
                *a -= size;
                write_memory(*a, size, which == number + 8 ? own : which < 8 ? m68k.d[which].all : m68k.a[which - 8]);
                m68k_left -= 2 * size;
            }
        return;
    }
    address = mode == AFTER ? m68k.a[number] : operand_of(op, size).address;
    for (int i = 0; i < 16; i++) {
        u32 *which = i < 8 ? &m68k.d[i].all : &m68k.a[i - 8];
        if (!(mask >> i & 1))
            continue;
        if (to_registers)
            *which = extended(read_memory(address, size), size);
        else
            write_memory(address, size, *which);
        address += size;
        m68k_left -= 2 * size;
    }
    if (mode == AFTER)
        m68k.a[number] = address;
}

static void jump(u32 op, int is_call)
{
    u32 address = operand_of(op, 4).address;

    if (is_call)
        PUSH_L(m68k.pc);
    m68k.pc = address;
}

static void group_4e(u32 op)
{
    u32 *a = &m68k.a[op & 7];

    switch (op >> 3 & 31) {
    case 8: case 9:
        m68k.pc = m68k_exception(32 + (op & 15), m68k.pc);
        return;
    case 10: {                                            /* LINK */
        s16 room = next_word();
        PUSH_L(*a);
        *a = SP;
        SP += room;
        return;
    }
    case 11:                                              /* UNLK */
        SP = *a;
        *a = POP_L();
        return;
    case 12:
        USER_STACK = *a;
        return;
    case 13:
        *a = USER_STACK;
        return;
    case 14:
        switch (op & 7) {
        case 0: case 1:                                   /* RESET, NOP */
            return;
        case 2:
            m68k_set_status(next_word());
            m68k.waits = 1;
            return;
        case 3:
            m68k.pc = m68k_return_from_exception();
            return;
        case 5:
            m68k.pc = POP_L();
            return;
        case 7:
            SET_FLAGS(POP_W());
            m68k.pc = POP_L();
            return;
        }
        break;
    default:
        if ((op & 0xC0) == 0x80 || (op & 0xC0) == 0xC0) {
            jump(op, (op & 0xC0) == 0x80);
            return;
        }
    }
    unknown();
}

static void group_4(u32 op)
{
    int size = 1 << (op >> 6 & 3), what = op >> 8 & 15;
    struct Operand o;

    if ((op & 0x1C0) == 0x1C0) {                          /* LEA */
        m68k.a[op >> 9 & 7] = operand_of(op, 4).address;
        return;
    }
    if ((op & 0xFF00) == 0x4E00) {
        group_4e(op);
        return;
    }
    if ((op & 0xFF80) == 0x4880 || (op & 0xFF80) == 0x4C80 || (op & 0xFFC0) == 0x48C0) {
        if ((op & 0x38) == 0) {                           /* EXT */
            size = op & 0x40 ? 4 : 2;
            o = operand_of(op, size);
            put(&o, extended(m68k.d[op & 7].all, size / 2));
            flags_of_result(get(&o), size);
        } else
            move_many(op);
        return;
    }
    if ((op & 0xFFC0) == 0x4840) {
        if ((op & 0x38) == 0) {                           /* SWAP */
            u32 *d = &m68k.d[op & 7].all;
            *d = *d << 16 | *d >> 16;
            flags_of_result(*d, 4);
        } else                                            /* PEA */
            PUSH_L(operand_of(op, 4).address);
        return;
    }
    if (size == 8) {
        if (what == 0) {                                  /* MOVE SR,ea */
            o = operand_of(op, 2);
            put(&o, m68k_status());
        } else if (what == 4 || what == 6) {              /* MOVE ea,CCR and ea,SR */
            o = operand_of(op, 2);
            if (what == 4)
                SET_FLAGS(get(&o));
            else
                m68k_set_status(get(&o));
        } else if (what == 10) {                          /* TAS */
            o = operand_of(op, 1);
            u32 value = get(&o);
            flags_of_result(value, 1);
            put(&o, value | 0x80);
        } else
            unknown();
        return;
    }
    if (what == 8 && size == 1) {                         /* NBCD */
        o = operand_of(op, 1);
        put(&o, m68k_negate_decimal(get(&o)));
        return;
    }
    o = operand_of(op, size);
    switch (what) {
    case 0: put(&o, subtract_with_x(0, get(&o), 8 * size)); return;
    case 2: put(&o, 0); flags_of_result(0, size); return;
    case 4: put(&o, subtract(0, get(&o), size)); return;
    case 6: {
        u32 r = ~get(&o);
        put(&o, r);
        flags_of_result(r, size);
        return;
    }
    case 10: flags_of_result(get(&o), size); return;
    }
    unknown();
}

static void group_5(u32 op)
{
    int size = 1 << (op >> 6 & 3), amount = op >> 9 & 7 ? op >> 9 & 7 : 8;

    if (size < 8) {                                       /* ADDQ, SUBQ */
        if ((op >> 3 & 7) == ADDRESS) {
            m68k.a[op & 7] += op & 0x100 ? -amount : amount;
            return;
        }
        struct Operand o = operand_of(op, size);
        put(&o, op & 0x100 ? subtract(get(&o), amount, size) : add(get(&o), amount, size));
    } else if ((op >> 3 & 7) == ADDRESS) {                /* DBcc */
        u32 from = m68k.pc;
        s16 distance = next_word();
        if (!is_true(op >> 8 & 15) && m68k.d[op & 7].half.low-- != 0)
            m68k.pc = from + distance;
    } else {
        struct Operand o = operand_of(op, 1);
        put(&o, is_true(op >> 8 & 15) ? 0xFF : 0);
    }
}

static void branch(u32 op)
{
    u32 from = m68k.pc;
    s32 distance = op & 0xFF ? (s8)op : (s16)next_word();
    int condition = op >> 8 & 15;

    if (condition == 1) {
        PUSH_L(m68k.pc);
        m68k.pc = from + distance;
    } else if (is_true(condition))
        m68k.pc = from + distance;
}

static void multiply_divide(u32 op, int multiply)
{
    struct Operand o = operand_of(op, 2);
    u32 *d = &m68k.d[op >> 9 & 7].all, value = get(&o);

    m68k_left -= multiply ? 50 : 116;
    if (multiply) {
        *d = op & 0x100 ? (u32)((s16)*d * (s16)value) : (*d & 0xFFFF) * value;
        flags_of_result(*d, 4);
    } else
        *d = op & 0x100 ? m68k_divide_signed(*d, value, 15) : m68k_divide_unsigned(*d, value, 15);
}

/* ABCD, SBCD, ADDX, SUBX: registers, or -(Ay),-(Ax) */
static void with_x(u32 op, int size, u32 (*function)(u32 a, u32 b, int bits))
{
    int mode = op & 8 ? BEFORE : DATA;
    struct Operand from = operand(mode, op & 7, size);
    u32 b = get(&from);
    struct Operand to = operand(mode, op >> 9 & 7, size);

    put(&to, function(get(&to), b, 8 * size));
}

static u32 add_decimal(u32 a, u32 b, int bits)
{
    (void)bits;
    return m68k_add_decimal(a, b);
}

static u32 subtract_decimal(u32 a, u32 b, int bits)
{
    (void)bits;
    return m68k_subtract_decimal(a, b);
}

static u32 add_extended(u32 a, u32 b, int bits)
{
    return add_with_x(a, b, bits);
}

static u32 subtract_extended(u32 a, u32 b, int bits)
{
    return subtract_with_x(a, b, bits);
}

/* Groups 8, 9, 11, 12, 13: a data register and an operand */
static void arithmetic(u32 op)
{
    int group = op >> 12, size = 1 << (op >> 6 & 3), number = op >> 9 & 7, to_memory = op & 0x100, mode = op >> 3 & 7;

    if (size == 8) {
        if (group == 8 || group == 12) {
            multiply_divide(op, group == 12);
            return;
        }
        size = op & 0x100 ? 4 : 2;                        /* ADDA, SUBA, CMPA */
        struct Operand o = operand_of(op, size);
        u32 value = extended(get(&o), size);
        if (group == 11)
            compare(m68k.a[number], value, 4);
        else
            m68k.a[number] += group == 13 ? value : 0u - value;
        return;
    }
    if (to_memory && mode < 2) {
        if (group == 8 || (group == 12 && size == 1)) {
            with_x(op, 1, group == 8 ? subtract_decimal : add_decimal);
            return;
        }
        if (group == 9 || group == 13) {
            with_x(op, size, group == 13 ? add_extended : subtract_extended);
            return;
        }
        if (group == 12) {                                /* EXG */
            u32 *one = (op & 0xF8) == 0x48 ? &m68k.a[number] : &m68k.d[number].all;
            u32 *other = (op & 0xF8) == 0x40 ? &m68k.d[op & 7].all : &m68k.a[op & 7];
            EXCHANGE(*one, *other);
            return;
        }
        if (mode == ADDRESS) {                            /* CMPM */
            struct Operand from = operand(AFTER, op & 7, size);
            u32 b = get(&from);
            struct Operand to = operand(AFTER, number, size);
            compare(get(&to), b, size);
            return;
        }
    }
    struct Operand o = operand_of(op, size), data = { DATA, size, number, 0, 0 }, *to = to_memory ? &o : &data;
    u32 a = get(to), b = get(to_memory ? &data : &o), r;
    switch (group) {
    case 8: r = a | b; break;
    case 9: put(to, subtract(a, b, size)); return;
    case 11:
        if (!to_memory) {
            compare(a, b, size);
            return;
        }
        r = a ^ b;
        break;
    case 12: r = a & b; break;
    default: put(to, add(a, b, size)); return;
    }
    flags_of_result(r, size);
    put(to, r);
}

static u32 shifted(int what, int left, u32 value, u32 count, int bits)
{
    enum { ALL = 31 };

    switch (what) {
    case 0: return left ? shift_left_signed(value, count, bits, ALL) : shift_right_signed(value, count, bits, ALL);
    case 1: return left ? shift_left(value, count, bits, ALL) : shift_right(value, count, bits, ALL);
    case 2: return rotate_through_x(value, count, bits, left, ALL);
    default: return rotate(value, count, bits, left, ALL);
    }
}

static void shift(u32 op)
{
    int size = 1 << (op >> 6 & 3), left = op >> 8 & 1, number = op >> 9 & 7;
    struct Operand o;

    if (size == 8) {                                      /* a word in memory */
        o = operand_of(op, 2);
        put(&o, shifted(number, left, get(&o), 1, 16));
        return;
    }
    o = operand(DATA, op & 7, size);
    put(&o, shifted(op >> 3 & 3, left, get(&o), op & 0x20 ? m68k.d[number].all & 63 : number ? (u32)number : 8, 8 * size));
}

void m68k_interpret(void)
{
    u32 op = next_word();

    m68k_done++;
    m68k_interpreted++;
    switch (op >> 12) {
    case 0: group_0(op); break;
    case 1: move(op, 1); break;
    case 2: move(op, 4); break;
    case 3: move(op, 2); break;
    case 4: group_4(op); break;
    case 5: group_5(op); break;
    case 6: branch(op); break;
    case 7:
        m68k.d[op >> 9 & 7].all = (u32)(s8)op;
        flags_of_result((u32)(s8)op, 4);
        break;
    case 8: case 9: case 11: case 12: case 13: arithmetic(op); break;
    case 14: shift(op); break;
    default: unknown();
    }
}
