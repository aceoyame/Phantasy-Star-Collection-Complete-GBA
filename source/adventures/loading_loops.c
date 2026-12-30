/* loading_loops.c - three loops of the text adventures as native code.
 *
 * All eight games share the same library, at the same addresses.  These loops of it do most of the work while a scene loads.
 * They are called in place of the translated routine and leave every register of the 68000 as the original would. */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed short s16;

/* the 68000 as the translated code keeps it */
struct Cpu {
    u32 d[8], a[8];
    u32 unknown[2];
    u32 pc;
    u32 unknown_too[5];
    u16 sr;                                   /* the flags in the low bits: X N Z V C */
};

#define CPU          ((struct Cpu *)0x030062F8)
#define WORK_RAM     ((u16 *)0x02000288)                                     /* 64 KB, 16 bit numbers ready to read */
#define RAM8(offset) (((u8 *)0x02000288)[((offset) & 0xFFFF) ^ 1])
#define SOUND_RAM    ((u8 *)0x02010288)                                      /* 8 KB of the Z80 */
#define ROM_PAGES    ((const u8 *const *)0x0203BEB8)                         /* 64 pages of 4 KB, loaded when needed */
#define ROUTINE(n)   (0x7E000000u | (n))                                     /* "go on with translated routine n" */

enum {
    ZERO = 4,
    GO_ON = 4                                 /* result: the dispatcher continues at CPU->pc */
};

/* RTS */
static void return_to_caller(void)
{
    u32 sp = CPU->a[7] & 0xFFFF;

    CPU->pc = (u32)WORK_RAM[sp >> 1] << 16 | WORK_RAM[((sp + 2) & 0xFFFF) >> 1];
    CPU->a[7] += 4;
}

/* The slow way counts every byte that goes to the sound memory; so must we. */
static void count_sound_writes(u32 bytes)
{
    *(u32 *)0x0300061C += bytes;
    *(u32 *)0x03000510 += bytes;
}

static inline u32 read8(u32 address)
{
    address &= 0xFFFFFF;
    return address < 0x40000 ? ROM_PAGES[address >> 12][address & 0xFFF] : RAM8(address);
}

/* 366C: clears the 8 KB of the Z80; the original writes each byte and reads it back */
u32 clear_sound_memory(void)
{
    u32 *p = (u32 *)SOUND_RAM;

    for (int i = 0; i < 0x800; i += 4) {
        p[i] = 0;
        p[i + 1] = 0;
        p[i + 2] = 0;
        p[i + 3] = 0;
    }
    count_sound_writes(0x2000);
    CPU->d[0] = 0xFFFF | (CPU->d[0] & 0xFFFF0000);
    CPU->d[1] = 15;                           /* tries left per byte */
    CPU->a[0] = 0xA02000;
    CPU->sr = (CPU->sr & ~15) | ZERO;
    return_to_caller();
    return GO_ON;
}

/* 3576-3590: copies D0+1 bytes from (A0)+ to the Z80, from address D1 on; each byte is read back */
u32 copy_to_sound_memory(void)
{
    u32 count = (CPU->d[0] & 0xFFFF) + 1, from = CPU->a[0], to = (s16)CPU->d[1], byte = 0;

    count_sound_writes(count);
    for (u32 i = 0; i < count; i++) {
        byte = read8(from + i);
        SOUND_RAM[(to + i) & 0x1FFF] = byte;
    }
    CPU->a[0] = from + count;
    CPU->a[1] = 0xA00000 + to + count;
    CPU->d[1] = (CPU->d[1] & ~255u) | byte;
    CPU->d[3] = 15;
    CPU->d[0] |= 0xFFFF;
    CPU->sr = (CPU->sr & ~15) | ZERO;
    CPU->pc = ROUTINE(0x3AC);
    return GO_ON;
}

/* 39A4-39CE: unpacks tiles.
 *
 * A stream of bits.  A code of up to 7 bits is looked up in a table (length, value); a code from 60h on means that the value
 * follows as 8 plain bits.  Every value is XORed with the byte before it.
 *     A0 packed data, A1 table, A3 end of the output, A4 output, D1 first code, D4 last byte, D5 bits, D6 number of bits */
u32 decode_graphics(void)
{
    u32 in = CPU->a[0], bits = CPU->d[5] & 0xFFFF, bit_count = CPU->d[6] & 0xFFFF, shift = 0, length;
    u32 code = CPU->d[1] & 0xFFFF, out = CPU->a[4], end = CPU->a[3], table = CPU->a[1], byte = CPU->d[4] & 255;
    const u8 *page = 0;
    u32 page_number = ~0u;

/* the next byte of the packed data; the page pointer is only looked up when the page changes */
#define NEXT_BYTE()                                                                                                    \
    ({                                                                                                                 \
        u32 address = in & 0xFFFFFF;                                                                                   \
        in++;                                                                                                          \
        address < 0x40000 ? ((address >> 12) != page_number ? (page_number = address >> 12, page = ROM_PAGES[page_number]) : 0,   \
                             page[address & 0xFFF])                                                                    \
                          : RAM8(address);                                                                             \
    })
/* takes n bits away and fills up when fewer than 9 are left */
#define SKIP_BITS(n)                                                                                                   \
    do {                                                                                                               \
        bit_count = (bit_count - (n)) & 0xFFFF;                                                                        \
        if (bit_count < 9) {                                                                                           \
            bit_count += 8;                                                                                            \
            bits = (bits << 8) & 0xFFFF;                                                                               \
            bits |= NEXT_BYTE();                                                                                       \
        }                                                                                                              \
    } while (0)

    for (;;) {
        if (code < 0x60) {
            length = RAM8(table + 2 * code);
            code = RAM8(table + 2 * code + 1);
            SKIP_BITS(length);
        } else {
            SKIP_BITS(2);
            shift = bit_count - 8;
            code = (bits >> shift) & 255;
            length = 8;
            SKIP_BITS(8);
        }
        byte ^= code;
        RAM8(out) = byte;
        out++;
        if (out >= end)
            break;
        shift = bit_count - 7;
        code = (bits >> shift) & 127;
    }

    CPU->a[0] = in;
    CPU->a[4] = out;
    CPU->d[0] = length;
    CPU->d[1] = (CPU->d[1] & 0xFFFF0000) | code;
    CPU->d[4] = (CPU->d[4] & ~255u) | byte;
    CPU->d[5] = (CPU->d[5] & 0xFFFF0000) | bits;
    CPU->d[6] = (CPU->d[6] & 0xFFFF0000) | bit_count;
    CPU->d[7] = (CPU->d[7] & 0xFFFF0000) | (shift & 0xFFFF);
    CPU->sr = (CPU->sr & ~15) | (out == end ? ZERO : 0);
    CPU->pc = ROUTINE(0x50B);
    return GO_ON;
}
