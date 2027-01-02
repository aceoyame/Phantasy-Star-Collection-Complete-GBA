/* Translator.c - see Translator.h */
#include "common.h"
#include <string.h>
#include "SdCache/SdCache.h"
#include "VirtualMachine/VMDtcm.h"
#include "cp15.h"
#include "Translator.h"

static void ic_invalidateRange(const void *from, u32 size)
{
    for (u32 line = (u32)from & ~31; line < (u32)from + size; line += 32)
#ifdef __arm__                                  /* tests/nds/translator_runs.c runs on another processor */
        asm volatile("mcr p15, 0, %0, c7, c5, 1" :: "r"(line));
#else
        ;
#endif
}

enum { AL = 14, PC = 15, LR = 14 };

#define ROM_BIT 0x08000000
#define IS_ROM(address) ((address) >> 25 >= 4 && (address) < 0x0E000000)
#define ONE_IMAGE(place) ((place) & 0x09FFFFFF)                 /* the cartridge can be seen three times */

/* ---- tables ---- */

enum { PLACES = 16384, TRAPS = 16384, RETURNS = 16384, LITERALS = 128, MARGIN = 0x2000 };

enum Kind { K_JUMP, K_CALL, K_REGISTER, K_THUMB_ADD, K_TABLE_ADD, K_TABLE_LOAD, K_STACK_CODE, K_RETURN_PLACE, K_UNKNOWN, K_BANKED_LOAD, K_OVERLAP_LOAD, K_IWRAM_PC_LOAD, K_NARROW, K_VENEER, K_BLOCK, K_COPY };

struct Trap {
    u32 place;                                  /* the goal, or the value of the program counter */
    u32 what;                                   /* the kind; the instruction of the game from bit 4 on, as far as it is needed */
};

[[gnu::section(".ewram.bss")]] static struct { u32 place, code; } places[PLACES];
[[gnu::section(".ewram.bss")]] static struct Trap traps[TRAPS];
[[gnu::section(".ewram.bss")]] static struct { u32 code, place; } returns[RETURNS];              /* in the order of code */
[[gnu::section(".ewram.bss")]] struct TrCounts tr_counts;
[[gnu::section(".ewram.bss")]] static struct { u32 *site; u32 value; } literals[LITERALS];
[[gnu::section(".ewram.bss")]] u32 tr_unknown[4];                /* for whoever looks for a fault: what could not be translated */

#ifdef TR_LOG
[[gnu::section(".ewram.bss")]] u32 tr_log[4096];                /* the last places, for the test */
u32 tr_log_end;
#endif
static u32 used_places, used_returns, used_literals, used_traps, free_trap;
static u32 *next;                               /* the next free word of the area */
static int is_call;                             /* "mov lr, pc" has just been written: the jump after it comes back */

/* ---- the cartridge ---- */

static u32 word_at(u32 address)
{
    const u8 *piece = (const u8 *)sdc_getRomBlock(address);
    return *(const u32 *)(piece + (address & SDC_BLOCK_MASK & ~3));
}

static u32 half_at(u32 address)
{
    const u8 *piece = (const u8 *)sdc_getRomBlock(address);
    return *(const u16 *)(piece + (address & SDC_BLOCK_MASK & ~1));
}

static u32 byte_at(u32 address)
{
    return ((const u8 *)sdc_getRomBlock(address))[address & SDC_BLOCK_MASK];
}

/* ---- what has been translated ---- */

static u32 first_try(u32 place)
{
    return (place * 0x9E3779B1u) >> 18;         /* 14 bits */
}

static u32 look_up(u32 place)
{
    for (u32 i = first_try(place); places[i].place; i = (i + 1) & (PLACES - 1))
        if (places[i].place == place)
            return places[i].code;
    return 0;
}

static void remember(u32 place, const void *code)
{
    u32 i = first_try(place);

    while (places[i].place)
        i = (i + 1) & (PLACES - 1);
    places[i].place = place;
    places[i].code = (u32)code;
    used_places++;
}

static void forget_everything(void)
{
    memset(places, 0, sizeof places);
    for (u32 i = 0; i < TRAPS; i++)
        traps[i].place = i + 1;                 /* a list of the free ones */
    /* Permanent slots for the collection's copied RAM routines. */
    traps[0x3bff].place=~0u;
    static const u32 loads[]={0x0791f100,0x0793f100,0x0792f101,0x0791f102,
        0x07910000,0x07910100,0x01d110b0,0,0x07d10000,0x07f10000,0x05d11001,0x05d11003};
    for(unsigned j=0;j<12;j++){
        u32 kind=j<4?K_IWRAM_PC_LOAD:j==6?K_NARROW:j==7?K_VENEER:K_OVERLAP_LOAD;
        traps[TRAPS-1-j].what=kind|(loads[j]<<4);
    }
    for(unsigned n=0;n<32;n++){
        traps[0x3c00+16*n].what=K_BANKED_LOAD|((0x07d4e02cu|(n<<7))<<4);
        traps[0x3e00+16*n].what=K_BANKED_LOAD|((0x07d7e02cu|(n<<7))<<4);
    }
    /* The renderer relocates these instructions onto the stack.
     * Keep their dispatch slots stable when the code cache is flushed. */
    static const u32 copies[] = {0x00cb00b2,0x04d02001,0x04812004,0x08a10388,0x08a10088,0x04813004,0x08ac0c00};
    for (unsigned i=0;i<7;i++) traps[0x3fe1+i+(i==6)].what=K_COPY|(copies[i]<<4);
    traps[0x3fe7].what=K_NARROW|(0x01d990b0u<<4);
    /* PSIV reads SRAM from copied IWRAM. Preserve the offset across the abort. */
    traps[0x3fe9].what=K_OVERLAP_LOAD|(0x07d00001u<<4);
    traps[0x3fea].what=K_BANKED_LOAD|(0x7dee004u<<4);
    traps[0x3feb].what=K_NARROW|(0x19ee0b3u<<4);
    traps[0x3fec].what=K_BANKED_LOAD|(0x593e000u<<4);
    traps[0x3fed].what=K_BANKED_LOAD|(0x0796e104u<<4);
    /* Battle tile conversion reads its masks into guest LR. */
    traps[0x3fee].what=K_BANKED_LOAD|(0x051ce0f0u<<4);
    /* Menu PCM interpolation uses pre-indexed signed sample loads. */
    traps[0x3fd1].what = K_NARROW | (0x01f310d1u << 4);
    traps[0x3fd2].what = K_NARROW | (0x01b300d9u << 4);
    /* Diagnostic: copied IWRAM LDRB r1,[r2],#1 in PS1 map-buffer producer. */
    traps[0x3fef].what=K_OVERLAP_LOAD|(0x04d21001u<<4);
    free_trap = 0;
    used_places = used_returns = used_literals = used_traps = 0;
    next = (u32 *)TR_AREA;
}

void tr_init(void)
{
    forget_everything();
    memset(&tr_counts, 0, sizeof tr_counts);
}

/* ---- writing code ---- */

static void put(u32 instruction)
{
    *next++ = instruction;
}

static void put_trap(u32 condition, u32 kind, u32 place, u32 instruction)
{
    u32 number = free_trap;

    if (number >= TRAPS) {                      /* never seen; tr_find() makes room long before */
        put(0xE7FFFFFF);
        return;
    }
    used_traps++;
    free_trap = traps[number].place;
    traps[number].place = place;
    traps[number].what = kind | instruction << 4;
    tr_counts.traps++;
    put(condition << 28 | TR_TRAP | (number >> 4) << 8 | (number & 15));
}

/* Keep effective-address operands intact until the explicit bus read returns.
 * A faulting native load must not destroy its own base or offset register. */
static void put_transfer(u32 op, u32 place)
{
    u32 rn = op >> 16 & 15, rd = op >> 12 & 15, rm = op & 15;
    /* ARM STRH pre-index with writeback. PSIV clears OAM with
     * strh r9,[r0,r8]! then adds 8 minus the OAM base. A double
     * update misses the 1024 byte sentinel and overwrites IWRAM. */
    if ((op&0x0f3000f0u)==0x012000b0u && rn!=PC && rd!=PC && rn!=rd &&
        ((op&0x400000u) || (!(op&0xf00u) && rm!=PC))) {
        u32 add=(op&0xf0000000u)|((op&0x800000u)?0x00800000u:0x00400000u)
                |rn<<16|rn<<12;
        put(op&~0x00200000u);
        if(op&0x400000u) put(add|0x02000000u|((op>>4)&0xf0)|(op&15));
        else put(add|rm);
        return;
    }
    /* ARM halfword post-index with an immediate displacement. Split the
     * writeback from a transfer which can take a VRAM data abort. */
    if ((op & 0x0f6000f0u)==0x004000b0u && rn!=rd && rn!=PC && rd!=PC) {
        u32 offset=((op>>4)&0xf0)|(op&15);
        put((op & ~0xf0fu)|0x01000000u);
        if (offset) put((op & 0xf0000000u) | ((op&0x800000)?0x02800000u:0x02400000u)
                          | rn<<16 | rn<<12 | offset);
        return;
    }
    if ((op&0x0f300090)==0x01100090 && (op&0x60) && rn!=PC && rd!=PC &&
        ((op&0x400000)||(rm!=PC&&!(op&0xf00))) &&
        (rn==rd||(!(op&0x400000)&&rm==rd)))
        put_trap(op>>28,K_NARROW,place,op&0xfffffff);
    else if ((op & 0x0D300000) == 0x05100000 && rn != PC && rd != PC &&
        (!(op & 0x02000000) || (!(op & 0x10) && rm != PC)) &&
        (rn == rd || ((op & 0x02000000) && rm == rd)))
        put_trap(op >> 28, K_OVERLAP_LOAD, place, op & 0x0FFFFFFF);
    else
        put(op);
}

/* Keep writeback outside the faulting transfer. */
static void put_block(u32 op){
    u32 rn=op>>16&15,mask=op&65535;
    if((op&0x00500000)==0x00100000 && rn!=PC && rn!=13 && mask &&
       !(mask&0x8000) && ((mask&(0x6000u|(1u<<rn))) ||
       ((op&0x00200000)&&(op&0x01800000)!=0x00800000))){
        put_trap(op>>28,K_BLOCK,0,op&0xfffffff);
    }else if((op&0x0fe00000)==0x08a00000 && rn!=PC && mask &&
             !(mask&((1u<<rn)|0x8000))){
        u32 bytes=0;
        for(;mask;mask&=mask-1)bytes+=4;
        put(op&~0x200000u);
        put((op&0xf0000000)|0x02800000|rn<<16|rn<<12|bytes);
    }else put(op);
}

/* The twelve bits of an immediate operand, or -1. */
static int immediate(u32 value)
{
    for (u32 turn = 0; turn < 32; turn += 2) {
        u32 turned = turn ? value << turn | value >> (32 - turn) : value;
        if (turned < 256)
            return turn / 2 << 8 | turned;
    }
    return -1;
}

static void put_constant(u32 condition, u32 rd, u32 value)
{
    int operand = immediate(value);

    if (operand >= 0 && rd != PC) {
        put(condition << 28 | 0x03A00000 | rd << 12 | operand);          /* mov */
    } else if ((operand = immediate(~value)) >= 0 && rd != PC) {
        put(condition << 28 | 0x03E00000 | rd << 12 | operand);          /* mvn */
    } else {
        literals[used_literals].site = next;
        literals[used_literals++].value = value;
        put(condition << 28 | 0x059F0000 | rd << 12);                    /* ldr rd, [pc, #...]: put_literals() */
    }
}

/* rd += value, without a free register and without touching the flags */
static void put_add(u32 condition, u32 rd, u32 value)
{
    for (u32 byte = 0; byte < 4; byte++)
        if (value >> 8 * byte & 0xFF)
            put(condition << 28 | 0x02800000 | rd << 16 | rd << 12 | ((16 - 4 * byte) & 15) << 8 | (value >> 8 * byte & 0xFF));
}

static void put_literals(void)
{
    u32 *const first = next;

    for (u32 i = 0; i < used_literals; i++) {
        u32 *at = first;
        while (at < next && *at != literals[i].value)
            at++;
        if (at == next)
            put(literals[i].value);
        s32 offset = (s32)at - (s32)literals[i].site - 8;
        *literals[i].site = offset >= 0 ? *literals[i].site | offset : (*literals[i].site & ~0x00800000) | -offset;
    }
    used_literals = 0;
}

static u32 branch(u32 condition, u32 with_link, const u32 *site, u32 goal)
{
    return condition << 28 | 0x0A000000 | with_link << 24 | ((goal - (u32)site - 8) >> 2 & 0xFFFFFF);
}

/* A jump or a call to a place in the cartridge.  If it is not translated yet, a trap that turns into the branch. */
static void put_jump(u32 condition, u32 with_link, u32 place)
{
    place = ONE_IMAGE(place);
    u32 code = look_up(place);

    if (code)
        put(branch(condition, with_link, next, code));
    else
        put_trap(condition, with_link ? K_CALL : K_JUMP, place, 0);
}

/* The next word of the area is a return address; it stands for this place. */
static void note_return(u32 place)
{
    returns[used_returns].code = (u32)next;
    returns[used_returns++].place = place;
}

static void put_unknown(u32 condition, u32 place, u32 instruction)
{
    put_trap(condition, K_UNKNOWN, place, instruction);
}

/* ---- ARM ---- */

/* The same instruction leads into itself: one word, and the program goes somewhere else.  Then "mov lr, pc" before it can stay. */
static int leaves_in_one_word(u32 op)
{
    return (op & 0x0FFFFFF0) == 0x012FFF10 && (op & 15) != PC ? 1 : (op & 0x0FFFFFF0) == 0x01A0F000 && (op & 15) != PC ? 1 :
           (op & 0x0C10F000) == 0x0410F000 && (op >> 16 & 15) != PC ? 1 : (op & 0x0F7FF000) == 0x051FF000;
}

/* Returns 0 if the program never comes to the next instruction. */
static int put_arm(u32 place, u32 op)
{
    const u32 condition = op >> 28, always = condition == AL, rn = op >> 16 & 15, rd = op >> 12 & 15, rm = op & 15, pc = place + 8;

    if ((op & ~3u)==0xe7f3fffcu && place>=0x086d47c0 && place<0x086d87c0) {
        put(op);
        return 0;
    }
    /* ARMv4 LDRB register-offset post-indexed transfer with valid operands.
     * Bus access uses original base; commit writeback after the read.
     * Exclude LDRBT, PC operands, NV, and unpredictable Rd == Rn. */
    if (condition!=15 && (op&0x0f700010u)==0x06500000u && rn!=PC && rd!=PC && rm!=PC && rn!=rd) {
        put_trap(condition,K_OVERLAP_LOAD,place,op&0x0fffffffu);
        return 1;
    }
    if (condition == 15)                        /* never, on this processor */
        return 1;
    if ((op & 0x0E000000) == 0x0A000000) {      /* b, bl */
        put_jump(condition, op >> 24 & 1, pc + ((s32)(op << 8) >> 6));
        if (op & 0x01000000)
            note_return(place + 4);
        return (op & 0x01000000) || !always;
    }
    if ((op & 0x0FFFFFF0) == 0x012FFF10) {      /* bx */
        if (rm == PC)
            put_jump(condition, 0, pc);
        else
            put(op);
        return !always;
    }
    if ((op & 0x0FBF0FFF) == 0x010F0000) {      /* mrs: the virtual machine knows the answer */
        put((op & 0xF0400000) | 0x01A00090 | rd);
        return 1;
    }
    if ((op & 0x0FB0FFF0) == 0x0120F000) {      /* msr with a register */
        put((op & 0x004F0000) == 0x00080000 ? op : (op & 0xF04F000F) | 0x01800090);       /* the flags alone are ours */
        return 1;
    }
    if ((op & 0x0FB0F000) == 0x0320F000) {      /* msr with a number */
        put((op & 0x004F0000) == 0x00080000 ? op : (op & 0xF04F000F) | 0x01900090 | (op & 0x00000FF0) << 4);
        return 1;
    }
    if ((op & 0x0F7F0000) == 0x051F0000) {      /* ldr, ldrb: a constant beside the code */
        u32 address = op & 0x00800000 ? pc + (op & 0xFFF) : pc - (op & 0xFFF);
        u32 value = op & 0x00400000 ? byte_at(address) : word_at(address);
        if (!(op & 0x00400000) && (address & 3))
            value = value >> 8 * (address & 3) | value << (32 - 8 * (address & 3));
        if (rd == PC) {
            value &= ~3;
            if (IS_ROM(value))
                put_jump(condition, 0, value);
            else
                put_constant(condition, PC, value);
            return !always;
        }
        put_constant(condition, rd, value);
        return 1;
    }
    if ((op & 0x0E1F0010) == 0x061F0000) {      /* ldr with a register, from a table beside the code */
        if (rd == PC) {
            put_trap(condition, K_TABLE_LOAD, pc, op & 0x00FFFFFF);
            return !always;
        }
        if (rd == rm)
            put_unknown(condition, place, op & 0x0FFFFFFF);
        else {
            put_constant(condition, rd, pc);
            put((op & ~0x000F0000) | rd << 16);
        }
        return 1;
    }
    if ((op & 0x0C000000) == 0x04000000) {      /* the other ldr and str */
        if (rn == PC || (!(op & 0x00100000) && rd == PC))
            put_unknown(condition, place, op & 0x0FFFFFFF);
        else if ((op & 0x0ff0fff0u)==0x0790f100u && rm!=PC) {
            /* Register-based ARM jump tables in translated code use the
             * same checked memory path as the copied IWRAM tables. */
            put_trap(condition,K_IWRAM_PC_LOAD,place,op&0x0fffffffu);
        }
        else if ((op & 0x01300000) == 0x01100000 && (rd == 13 || rd == LR) &&
                 (!(op & 0x02000000) || (!(op & 0x10) && rm != PC))) {
            /* Use the VM's explicit bus access for a word load into a banked
             * register. The trap keeps the guest register set distinct from
             * exception-mode SP/LR; no temporary guest stack storage. */
            put_trap(condition, K_BANKED_LOAD, place, op & 0x0FFFFFFF);
            return 1;
        }
        else if (!(op & 0x02000000) && rd != PC &&
                 (!((op & 0x00100000) && rn == rd)) &&
                 ((op & 0x01000000) || !(op & 0x00200000)) &&
                 (!(op & 0x01000000) || (op & 0x00200000))) {
            /* A transfer with immediate base writeback is two native operations.
             * Keep the memory offset as an ARM load/store immediate (12 bits);
             * ALU immediates have a different, rotated 8-bit encoding.
             * No flags are changed, and both operations retain the condition.
             * Writeback with Rd==Rn on loads and LDR pc are left to the VM. */
            const u32 offset = op & 0xFFF;
            const u32 alu = condition << 28 | (op & 0x00800000 ? 0x02800000 : 0x02400000)
                            | rn << 16 | rn << 12;
            /* Guest post-indexed transfers access the original base. */
            put_transfer(op & 0x01000000 ? op & ~0x00200000 :
                (op | 0x01800000) & ~0x00200FFF, place);
            if (offset & 0xFF)
                put(alu | (offset & 0xFF));
            if (offset & 0xF00)
                put(alu | 0xC00 | (offset >> 8));
        } else
            put_transfer(op, place);
        return !(always && (op & 0x00100000) && rd == PC);
    }
    if ((op & 0x0E000000) == 0x08000000) {      /* ldm, stm */
        if ((op & 0x00300000) == 0x00300000 && (op >> rn & 1))
            op &= ~0x00200000;                  /* what is loaded wins, as on the older processor */
        put_block(op);
        return !(always && (op & 0x00108000) == 0x00108000);
    }
    if ((op & 0x0C000000) == 0 && !(!(op & 0x02000000) && (op & 0x90) == 0x90)) {         /* to calculate */
        const u32 what = op >> 21 & 15, sets_flags = op >> 20 & 1, has_number = op >> 25 & 1;
        const u32 reads_rn = what != 13 && what != 15, writes_rd = what < 8 || what > 11;
        const u32 rn_is_pc = reads_rn && rn == PC, rm_is_pc = !has_number && rm == PC;

        if (!rn_is_pc && !rm_is_pc) {
            if (!writes_rd || rd != PC) {
                put(op);
                return 1;
            }
            if (!sets_flags) {                  /* a jump */
                if (rn == 13 || rm == 13)       /* to code on the stack */
                    put_trap(condition, K_STACK_CODE, pc, op & 0x0FFFFFFF);
                else
                    put(op);
            } else if ((op & 0x0FFFFFF0) == 0x01B0F000) {                   /* movs pc, rm: the end of an exception */
                put((op & 0xF000000F) | 0x0E640000);
            } else if (has_number) {            /* subs pc, rn, #number */
                put((op & 0xF0000000) | 0x0E600000 | (op & 0x01E00000) >> 4 | rn | (op & 0xFFF) << 5);
            } else {
                put_unknown(condition, place, op & 0x0FFFFFFF);
            }
            return !always;
        }
        if (what == 13 && !sets_flags && !(op & 0xFF0)) {                   /* mov rd, pc */
            if (rd == LR && leaves_in_one_word(word_at(place + 4))) {
                put(op);                        /* the return address is that of the translated code */
                is_call = 1;
                returns[used_returns].code = (u32)next + 4;
                returns[used_returns++].place = pc;
                return 1;
            }
            put_constant(condition, rd, pc);
            return 1;
        }
        if ((what == 4 || what == 2) && rn_is_pc && has_number && !sets_flags) {          /* add, sub: an address beside the code */
            u32 turn = op >> 7 & 30, number = op & 0xFF;
            number = turn ? number >> turn | number << (32 - turn) : number;
            u32 value = what == 4 ? pc + number : pc - number;
            if (rd == PC) {
                put_jump(condition, 0, value & ~3);
                return !always;
            }
            put_constant(condition, rd, value);
            return 1;
        }
        if (what == 4 && rn_is_pc && !rm_is_pc && !has_number && !sets_flags && !(op & 0x10)) {              /* add rd, pc, rm */
            if (rd == PC) {
                put_trap(condition, K_TABLE_ADD, pc, op & 0xFFF);
                return !always;
            }
            if (rd == rm) {
                if (op & 0xFF0)
                    put(condition << 28 | 0x01A00000 | rd << 12 | (op & 0xFFF));
                put_add(condition, rd, pc);
            } else {
                put_constant(condition, rd, pc);
                put((op & ~0x000F0000) | rd << 16);
            }
            return 1;
        }
        put_unknown(condition, place, op & 0x0FFFFFFF);
        return 1;
    }
    if ((op & 0x0E1F0090) == 0x001F0090 && (op & 0x60)) {                   /* ldrh and its relatives beside the code */
        if ((op & 0x01600000) == 0x01400000) {
            u32 number = (op >> 4 & 0xF0) | rm, address = op & 0x00800000 ? pc + number : pc - number, value;
            value = (op & 0x60) == 0x20 ? half_at(address) : (op & 0x60) == 0x40 ? (u32)(s32)(s8)byte_at(address) : (u32)(s32)(s16)half_at(address);
            put_constant(condition, rd, value);
        } else {
            put_unknown(condition, place, op & 0x0FFFFFFF);
        }
        return 1;
    }
    put_transfer(op, place); /* multiplications, ldrh, swp, swi */
    return 1;
}

/* ---- Thumb, as ARM instructions ---- */

static int put_thumb(u32 place, u32 op, u32 *length)
{
    const u32 a = op & 7, b = op >> 3 & 7, c = op >> 6 & 7, number5 = op >> 6 & 31, number8 = op & 255, high = op >> 8 & 7, pc = place + 4;

    switch (op >> 12) {
    case 0:
    case 1:
        if ((op & 0x1800) != 0x1800)            /* lsl, lsr, asr */
            put(0xE1B00000 | a << 12 | number5 << 7 | (op >> 11 & 3) << 5 | b);
        else if (op & 0x0400)                   /* add, sub with a small number */
            put((op & 0x0200 ? 0xE2500000 : 0xE2900000) | b << 16 | a << 12 | c);
        else
            put((op & 0x0200 ? 0xE0500000 : 0xE0900000) | b << 16 | a << 12 | c);
        return 1;
    case 2:
        put(op & 0x0800 ? 0xE3500000 | high << 16 | number8 : 0xE3B00000 | high << 12 | number8);            /* cmp, mov */
        return 1;
    case 3:
        put((op & 0x0800 ? 0xE2500000 : 0xE2900000) | high << 16 | high << 12 | number8);
        return 1;
    case 4:
        if (op & 0x0800) {                      /* a constant beside the code */
            put_constant(AL, high, word_at((pc & ~2) + number8 * 4));
            return 1;
        }
        if (!(op & 0x0400)) {
            static const u32 forms[16] = {
                0xE0100000, 0xE0300000, 0xE1B00010, 0xE1B00030, 0xE1B00050, 0xE0B00000, 0xE0D00000, 0xE1B00070,   /* and eor lsl lsr asr adc sbc ror */
                0xE1100000, 0xE2700000, 0xE1500000, 0xE1700000, 0xE1900000, 0xE0100090, 0xE1D00000, 0xE1F00000    /* tst neg cmp cmn orr mul bic mvn */
            };
            const u32 what = op >> 6 & 15, form = forms[what];
            if ((form & 0x0FF0009F) == 0x01B00010)
                put(form | a << 12 | b << 8 | a);
            else if (what == 9)
                put(form | b << 16 | a << 12);
            else if (what == 13)
                put(form | a << 16 | a << 8 | b);
            else if (what == 8 || what == 10 || what == 11)
                put(form | a << 16 | b);
            else if (what == 15)
                put(form | a << 12 | b);
            else
                put(form | a << 16 | a << 12 | b);
            return 1;
        } else {                                /* with the high registers */
            const u32 to = a | (op >> 4 & 8), from = op >> 3 & 15;
            switch (op >> 8 & 3) {
            case 0:                             /* add */
                if (to == PC) {
                    put_trap(AL, K_THUMB_ADD, pc, from);
                    return 0;
                }
                if (from == PC)
                    put_add(AL, to, pc);
                else
                    put(0xE0800000 | to << 16 | to << 12 | from);
                return 1;
            case 1:                             /* cmp */
                if (to == PC || from == PC)
                    put_unknown(AL, place, op);
                else
                    put(0xE1500000 | to << 16 | from);
                return 1;
            case 2:                             /* mov */
                if (to == PC) {
                    put_trap(AL, K_REGISTER, pc, from);
                    return 0;
                }
                if (from == LR)                 /* perhaps there is a table behind the call: the compiler's switch() does that */
                    put_trap(AL, K_RETURN_PLACE, 0, 0);
                if (from == PC)
                    put_constant(AL, to, pc);
                else
                    put(0xE1A00000 | to << 12 | from);
                return 1;
            default:                            /* bx */
                if (from == PC)
                    put_jump(AL, 0, pc & ~3);
                else
                    put(0xE12FFF10 | from);
                return 0;
            }
        }
    case 5: {
        static const u32 forms[8] = { 0xE7800000, 0xE18000B0, 0xE7C00000, 0xE19000D0, 0xE7900000, 0xE19000B0, 0xE7D00000, 0xE19000F0 };
        put_transfer(forms[op >> 9 & 7] | b << 16 | a << 12 | c, place);
        return 1;
    }
    case 6:
        put_transfer((op & 0x0800 ? 0xE5900000 : 0xE5800000) | b << 16 | a << 12 | number5 * 4, place);
        return 1;
    case 7:
        put_transfer((op & 0x0800 ? 0xE5D00000 : 0xE5C00000) | b << 16 | a << 12 | number5, place);
        return 1;
    case 8:
        put_transfer((op & 0x0800 ? 0xE1D000B0 : 0xE1C000B0) | b << 16 | a << 12 | (number5 * 2 >> 4) << 8 | (number5 * 2 & 15),place);
        return 1;
    case 9:
        put((op & 0x0800 ? 0xE59D0000 : 0xE58D0000) | high << 12 | number8 * 4);
        return 1;
    case 10:
        if (op & 0x0800)
            put(0xE28D0F00 | high << 12 | number8);
        else
            put_constant(AL, high, (pc & ~2) + number8 * 4);
        return 1;
    case 11:
        if ((op & 0x0F00) == 0) {
            put((op & 0x80 ? 0xE24DDF00 : 0xE28DDF00) | (op & 0x7F));
            return 1;
        }
        if ((op & 0x0E00) == 0x0400) {          /* push */
            put(0xE92D0000 | number8 | (op & 0x100) << 6);
            return 1;
        }
        if ((op & 0x0E00) == 0x0C00) {          /* pop */
            put(0xE8BD0000 | number8 | (op & 0x100) << 7);
            return !(op & 0x100);
        }
        put_unknown(AL, place, op);
        return 1;
    case 12:
        if (op & 0x0800)
            put_block((number8 >> high & 1 ? 0xE8900000 : 0xE8B00000) | high << 16 | number8);
        else
            put_block(0xE8A00000 | high << 16 | number8);
        return 1;
    case 13:
        if ((op & 0x0F00) == 0x0F00) {
            put(0xEF000000 | number8 << 16);
        } else if ((op & 0x0F00) == 0x0E00) {
            put_unknown(AL, place, op);
        } else {
            put_jump(op >> 8 & 15, 0, (pc + ((s32)(op << 24) >> 23)) | 1);
        }
        return 1;
    case 14:
        if (op & 0x0800) {
            put_unknown(AL, place, op);
            return 1;
        }
        put_jump(AL, 0, (pc + ((s32)(op << 21) >> 20)) | 1);
        return 0;
    default: {                                  /* bl, in two halves */
        u32 other = half_at(place + 2);
        if ((op & 0x0800) || (other & 0xF800) != 0xF800) {
            put_unknown(AL, place, op);
            return 1;
        }
        put_jump(AL, 1, (pc + ((s32)(op << 21) >> 9) + (other & 0x7FF) * 2) | 1);
        note_return((place + 4) | 1);
        *length = 4;
        return 1;
    }
    }
}

/* ---- a block: until the program goes away for certain ---- */

static u32 translate(u32 place)
{
    enum { LONGEST = 200 };                     /* instructions; the constants behind them have to be within reach */
    u32 *const code = next;
    u32 at = place & ~1;

#ifdef TR_LOG
    tr_log[tr_log_end++ & 4095] = place;
#endif

    remember(place, code);
    for (int count = 0;; count++) {
        const int after_call = is_call;
        is_call = 0;
        if (count && !after_call) {
            u32 known = look_up(at | (place & 1));
            if (known || count == LONGEST || used_literals > LITERALS - 4) {
                put_jump(AL, 0, at | (place & 1));
                break;
            }
        }
        if (place & 1) {
            u32 length = 2;
            if (!put_thumb(at, half_at(at), &length))
                break;
            at += length;
        } else {
            if (!put_arm(at, word_at(at)) && !after_call)
                break;
            at += 4;
        }
    }
    put_literals();
    dc_drainWriteBuffer();
    ic_invalidateRange(code, (u32)next - (u32)code);
    tr_counts.blocks++;
    tr_counts.words = next - (u32 *)TR_AREA;
    return (u32)code;
}

/* ---- when the area is full ---- */

static u32 place_of_return(u32 code)
{
    u32 low = 0, high = used_returns;

    while (low < high) {
        u32 middle = (low + high) / 2;
        if (returns[middle].code < code)
            low = middle + 1;
        else
            high = middle;
    }
    return low < used_returns && returns[low].code == code ? returns[low].place : 0;
}

static void turn_back(u32 *word)
{
    if (*word - TR_AREA < TR_AREA_SIZE) {
        u32 place = place_of_return(*word);
        if (place)
            *word = place;
    }
}

/* All return addresses, in the registers and in the memory of the game, become places in the cartridge again. */
static void flush(u32 *registers)
{
    for (u32 *word = (u32 *)0x03000000; word < (u32 *)0x03008000; word++)
        turn_back(word);
    for (int i = 0; registers && i < 15; i++)
        turn_back(&registers[i]);
    forget_everything();
    dc_drainWriteBuffer();
    ic_invalidateAll();
    tr_counts.flushes++;
}

/* Not while an interrupt waits to go back into the middle of a block. */
static int is_full(void)
{
    return (u32)next > TR_AREA + TR_AREA_SIZE - 3 * MARGIN || used_places > PLACES * 3 / 4 || used_returns > RETURNS - 1024 ||
           used_traps > 0x3c00 - 1024;
}

extern u32 tr_interrupts;                       /* TranslatorAsm.s: so many have not come back */

/* ---- from the outside ---- */

static u32 find(u32 place, u32 *registers)
{
    place = ONE_IMAGE(place);
    u32 code = look_up(place);

    tr_counts.finds++;
    if (code)
        return code;
    if (is_full() && !tr_interrupts)
        flush(registers);
    return translate(place);
}

u32 tr_find(u32 place, u32 *registers)
{
#ifdef TR_LOG
    tr_log[tr_log_end++ & 4095] = place | 0x80000000;
    tr_log[tr_log_end++ & 4095] = registers[14];
#endif
    if (!IS_ROM(place)) {                       /* the game has lost its way */
        tr_unknown[0] = 0xBAD00000;
        tr_unknown[1] = place;
        while (1)
            ;
    }
    return find(place, registers);
}

/* Goes to an address that a game holds in a register, in Thumb state. */
static u32 go_in_thumb(u32 goal, u32 *registers)
{
    if (goal - TR_AREA < TR_AREA_SIZE)
        return goal & ~3;
    if (IS_ROM(goal))
        return find(goal | 1, registers);
    return goal | 1;
}

static u32 shifted(u32 value, u32 op, u32 cpsr)
{
    u32 by = op >> 7 & 31;

    switch (op >> 5 & 3) {
    case 0: return value << by;
    case 1: return by ? value >> by : 0;
    case 2: return (s32)value >> (by ? by : 31);
    default: return by ? value >> by | value << (32 - by) :
                         (value >> 1) | ((cpsr & 0x20000000u) << 2);
    }
}

u32 tr_trap(u32 instruction, u32 site, u32 *registers, u32 cpsr)
{
    const u32 number = (instruction >> 4 & 0xFFF0) | (instruction & 15);
    struct Trap trap = traps[number];
    const u32 op = trap.what >> 4;

    tr_counts.trap_calls++;
    switch (trap.what & 15) {
    case K_JUMP:
    case K_CALL: {
        u32 back = place_of_return(site + 4), flushes = tr_counts.flushes, code = find(trap.place, registers);
        if (tr_counts.flushes != flushes) {     /* the place of this trap is no more */
            if ((trap.what & 15) == K_CALL)
                registers[LR] = back;
            return code;
        }
        *(u32 *)site = branch(instruction >> 28, (trap.what & 15) == K_CALL, (u32 *)site, code);
        dc_drainWriteBuffer();
        ic_invalidateRange((void *)site, 4);
        traps[number].place = free_trap;
        free_trap = number;
        used_traps--;
        return site;
    }
    case K_REGISTER:                            /* mov pc, rm */
        return go_in_thumb(registers[op & 15], registers);
    case K_THUMB_ADD:                           /* add pc, rm */
        return find((trap.place + registers[op & 15]) | 1, registers);
    case K_TABLE_ADD:                           /* add pc, pc, rm, lsl #2 */
        return find((trap.place + shifted(registers[op & 15], op, cpsr)) & ~3, registers);
    case K_TABLE_LOAD: {                        /* ldr pc, [pc, rm, lsl #2] */
        u32 offset = shifted(registers[op & 15], op, cpsr), goal = word_at(op & 0x00800000 ? trap.place + offset : trap.place - offset) & ~3;
        return IS_ROM(goal) ? find(goal, registers) : goal;
    }
    case K_STACK_CODE: {                        /* add pc, sp, #number; mov pc, sp: the code has just been written */
        u32 goal = registers[op >> 16 & 15], turn = op >> 7 & 30, offset = op & 0xFF;
        if ((op >> 21 & 15) == 13)
            goal = registers[op & 15];
        else if (op & 0x02000000)
            goal += turn ? offset >> turn | offset << (32 - turn) : offset;
        else
            goal += shifted(registers[op & 15], op, cpsr);
        dc_drainWriteBuffer();
        ic_invalidateAll();
        return goal & ~3;
    }
    case K_IWRAM_PC_LOAD: {
        // ARMv4 LDR PC,[r1,r0,lsl #2], register state unchanged.
        u32 address = registers[op>>16&15] + (registers[op&15] << 2);
        u32 goal;
        if (IS_ROM(address)) {
            goal = word_at(address);
            u32 bits = (address & 3) * 8;
            if (bits) goal = goal >> bits | goal << (32 - bits);
        } else {
            extern u32 memu_load32FromC(u32 address);
            goal = memu_load32FromC(address);
        }
        goal &= ~3u;
        return IS_ROM(goal) ? find(goal, registers) : goal;
    }
    case K_COPY: {
        /* Post-indexed tile and run-length operations. Commit the base once
         * after the last transfer, even if the VM handles a VRAM access. */
        extern void memu_store16FromC(u32,u32);
        extern void memu_store32FromC(u32,u32);
        extern u32 memu_load8FromC(u32);
        u32 rn=op>>16&15, a=registers[rn], rd=op>>12&15;
        if (op & 0x08000000) {
            for (unsigned r=0;r<15;r++) if (op & (1u<<r)) {
                memu_store32FromC(a,registers[r]);
                a+=4;
            }
        } else if (op & 0x00100000) {
            registers[rd]=IS_ROM(a)?byte_at(a):memu_load8FromC(a);
            a++;
        } else if (op & 0x04000000) {
            memu_store32FromC(a,registers[rd]);
            a+=4;
        } else {
            memu_store16FromC(a,registers[rd]&65535);
            a+=2;
        }
        registers[rn]=a;
        return site+4;
    }
    case K_BLOCK: {
        extern u32 memu_load32FromC(u32);
        u32 rn=op>>16&15,base=registers[rn],mask=op&65535,bytes=0;
        for(u32 m=mask;m;m&=m-1)bytes+=4;
        u32 up=op>>23&1,pre=op>>24&1;
        u32 a=((up?base:base-bytes)&~3u)+(up==pre?4:0);
        for(unsigned r=0;r<15;r++)if(mask&(1u<<r)){
            registers[r]=IS_ROM(a)?word_at(a):memu_load32FromC(a);
            a+=4;
        }
        if((op&0x200000)&&!(mask&(1u<<rn)))registers[rn]=up?base+bytes:base-bytes;
        return site+4;
    }
    case K_VENEER:{
        u32 goal=*(const u32*)(site+24);
        return IS_ROM(goal)?find(goal,registers):goal;
    }
    case K_NARROW:{
        extern u32 memu_load16FromC(u32);
        extern u32 memu_load8FromC(u32);
        u32 base=registers[op>>16&15],off=op&0x400000?((op>>4)&240)|(op&15):registers[op&15];
        u32 a=op&0x800000?base+off:base-off,kind=op&96,v;
        if(kind==64||(kind==96&&(a&1)))v=(s8)(IS_ROM(a)?byte_at(a):memu_load8FromC(a));
        else{
            v=IS_ROM(a)?half_at(a):memu_load16FromC(a&~1u);
            if(kind==96)v=(s16)v;
            else if(a&1)v=v>>8|v<<24;
        }
        if (number == 0x3fd1 || number == 0x3fd2)
            registers[3] = a;
        registers[op>>12&15]=v;
        return site+4;
    }
    case K_OVERLAP_LOAD:
    case K_BANKED_LOAD: {
        u32 offset = op & 0x02000000 ? shifted(registers[op & 15], op, cpsr) : op & 0xFFF;
        u32 base = registers[op >> 16 & 15];
        u32 updated = op & 0x00800000 ? base + offset : base - offset;
        u32 address = (op & 0x01000000) ? updated : base;
        u32 value;
        if (op & 0x00400000) {
            extern u32 memu_load8FromC(u32 address);
            value = IS_ROM(address) ? byte_at(address) : memu_load8FromC(address);
        } else if (IS_ROM(address)) {
            /* The card reader may return an aligned block; ARM7TDMI word
             * loads rotate by the low two address bits. */
            value = word_at(address);
            const u32 bits = (address & 3) * 8;
            if (bits) value = value >> bits | value << (32 - bits);
        } else {
            extern u32 memu_load32FromC(u32 address);
            value = memu_load32FromC(address);
        }
        if (!(op&0x01000000) || (op&0x200000)) registers[op>>16&15]=updated;
        registers[op >> 12 & 15] = value;
        return site + 4;
    }
    case K_RETURN_PLACE:
        turn_back(&registers[LR]);
        return site + 4;
    default:
        tr_unknown[0] = 0xBAD00001;
        tr_unknown[1] = trap.place;
        tr_unknown[2] = op;
        tr_unknown[3] = site;
        while (1)
            ;
    }
}

/* An instruction that the processor does not know, and that is none of ours. */
void tr_unexpected(u32 instruction, u32 address)
{
    tr_unknown[0] = 0xBAD00002;
    tr_unknown[1] = instruction;
    tr_unknown[2] = address;
    while (1)
        ;
}
