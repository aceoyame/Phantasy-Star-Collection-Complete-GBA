/* ps4_names.c - Phantasy Star IV: the option NAMES, the people as they are called in the Japanese version.
 *
 *     - Names in windows and in battles come from the records of the people, seven letters at most.  They are changed there, and changed back,
 *       so the option can be switched at any time and in any save.
 *     - The story: the original unpacks one bank of dialogue for each map.  The ROM of the collection has the same banks with the Japanese
 *       names, and with the ends of lines where they have to be then.  One of those takes the place of the bank.
 *     - Two texts of the program itself speak of Chaz, and the lists of members are a little wider. */
#include "../megadrive/megadrive.h"
#include "hooks.h"
#include "megadrive_games.h"
#include "option_effects.h"
#include "ps4_game.h"

static int is_japanese(void)
{
    return option_value(4, OPT4_NAMES) == 1;
}

/* ---- the people ---- */

/* The letters of the windows: capitals from 01h, small ones from 39h */
enum { CAPITALS = 0x01, SMALL = 0x39, END_OF_NAME = 0xFE, NAME_ROOM = 8 };

static const struct {
    u8 who;
    const char *english, *japanese;
} people[] = {
    { 0, "Chaz", "Rudy" },   { 1, "Alys", "Lyla" },   { 3, "Rune", "Thray" }, { 4, "Gryz", "Pyke" },  { 5, "Rika", "Fal" },
    { 6, "Demi", "Freyna" }, { 7, "Wren", "Forren" }, { 8, "Raja", "SuRaja" }, { 9, "Kyra", "Shess" }, { 10, "Seth", "Seth" },
};
enum { PEOPLE = sizeof people / sizeof *people };

static int letter(char c)
{
    return !c ? END_OF_NAME : c >= 'a' ? SMALL + c - 'a' : CAPITALS + c - 'A';
}

static int record_has(u32 record, const char *name)
{
    do {
        if (P4RAM(record++) != letter(*name))
            return 0;
    } while (*name++);
    return 1;
}

/* Once a frame.  Nothing happens while the records are empty or a name is right already. */
void ps4_names_tick(void)
{
    int japanese = is_japanese();

    for (int i = 0; i < PEOPLE; i++) {
        const char *wrong = japanese ? people[i].english : people[i].japanese, *right = japanese ? people[i].japanese : people[i].english;
        u32 record = P4_RECORD(people[i].who);
        if (record_has(record, wrong) && !record_has(record, right))
            for (int k = 0; !k || right[k - 1]; k++)
                P4RAM(record + k) = letter(right[k]);
    }
}

/* ---- the cartridge ---- */

/* The lists of members are eight columns wide, one too few for Freyna, Forren and SuRaja.  A window: width, height, x, y, program. */
static void widen_member_lists(int japanese)
{
    enum { WINDOWS = 0x689C0, ROW = 8, COUNT = 225, WIDTH = 8 };
    const uint16_t *original = original_cartridge();

    for (u32 row = WINDOWS; row < WINDOWS + ROW * COUNT; row += ROW) {
        int height = M68K_BYTE(original, row + 1), x = M68K_BYTE(original, row + 2), y = M68K_BYTE(original, row + 3);
        if (M68K_BYTE(original, row) == WIDTH && height >= 5 && height <= 11 && height & 1 && (x == 0x02 || x == 0x12) && (y == 0x0B || y == 0x0D))
            cartridge_byte(row, japanese, WIDTH + 1);
    }
}

void ps4_names_into_cartridge(int japanese)
{
    static const u32 chaz[] = { 0x2A9F04, 0x2AA38E };     /* two texts of the program: a saved game; a lost battle */

    for (unsigned i = 0; i < sizeof chaz / sizeof *chaz; i++)
        for (int k = 0; k < 4; k++)
            cartridge_byte(chaz[i] + k, japanese, letter("Rudy"[k]));
    widen_member_lists(japanese);
}

/* ---- dialogue ---- */

/* The ROM of the collection holds the cartridge upside down, and a table of its 37 banks of dialogue. */
#define COLLECTION_BYTE(address) R8(0x08BA815B - (address))
enum { BANKS = 37, BANK_TABLE = 0x09052C80, BANK_ROW = 20, FIRST_BANK = 0x1D0000, DIALOGUE = 0xFF3000, LARGEST_BANK = 0x2000 };
#define PLACE_OF_BANK(bank) (FIRST_BANK + 16 * R16(BANK_TABLE + BANK_ROW * (bank) + 8))
#define SIZE_OF_BANK(bank)  R16(BANK_TABLE + BANK_ROW * (bank) + 10)

static struct { u32 from; int bits, left; } packed;

static int next_byte(void) { return COLLECTION_BYTE(packed.from++); }

static void next_bits(void)
{
    packed.bits = next_byte();
    packed.bits |= next_byte() << 8;
    packed.left = 16;
}

static int next_bit(void)
{
    int bit = packed.bits & 1;

    packed.bits >>= 1;
    if (!--packed.left)
        next_bits();
    return bit;
}

/* The packing that is known as Kosinski: single bytes, and pieces of what is there already.  Returns the number of bytes. */
static int unpack_bank(u32 from, u8 *out)
{
    int size = 0;

    packed.from = from;
    next_bits();
    for (;;) {
        int back, count;
        if (next_bit()) {
            if (size == LARGEST_BANK)
                return 0;
            out[size++] = next_byte();
            continue;
        }
        if (next_bit()) {
            int low = next_byte(), high = next_byte();
            back = 0x2000 - ((high >> 3) << 8 | low);
            count = (high & 7) + 2;
            if (count == 2) {
                count = next_byte() + 1;
                if (count == 1)
                    return size;
                if (count == 2)
                    continue;
            }
        } else {
            count = next_bit() << 1;
            count = (count | next_bit()) + 2;
            back = 0x100 - next_byte();
        }
        if (back > size || size + count > LARGEST_BANK)
            return 0;
        for (; count; count--, size++)
            out[size] = out[size - back];
    }
}

/* A bank is unpacked.  A0 = behind it in the cartridge, A1 = behind it in memory. */
static void dialogue_is_unpacked(void)
{
    static u8 text[LARGEST_BANK];
    int bank = -1, size = (int)(A1 & 0xFFFFFF) - DIALOGUE;

    if (!is_japanese())
        return;
    for (int i = 0; i < BANKS; i++)
        if ((u32)PLACE_OF_BANK(i) < (A0 & 0xFFFFFF) && (bank < 0 || PLACE_OF_BANK(i) > PLACE_OF_BANK(bank)))
            bank = i;
    if (bank < 0 || (int)SIZE_OF_BANK(bank) != size || unpack_bank(PLACE_OF_BANK(bank), text) != size)
        return;                               /* not one with names in it */
    for (int i = 0; i < size; i++)
        G8(DIALOGUE + i) = text[i];
}

const struct Hook ps4_name_hooks[] = {
    { PS4_DIALOGUE, dialogue_is_unpacked },
    { 0, 0 },
};
