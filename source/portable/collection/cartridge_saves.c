/* cartridge_saves.c - see cartridge_saves.h */
#include <string.h>
#include "collection.h"
#include "cartridge_saves.h"
#include "megadrive_games.h"

enum {
    SECOND_COPIES = 0x1000,                   /* II and III keep every save twice, so far behind the first */

    SAVES_2 = 4, SIZE_2 = 0x400,
    SAVES_3 = 2, SIZE_3 = 0x800,
    LARGEST = SIZE_3,

    GBA_2 = 0x0800,                           /* places in the save memory */
    GBA_3 = 0x1000,
    GBA_4 = 0x2000,
    GBA_4_SIZE = 0x1F00                       /* all that IV uses */
};

static int read_16(const uint8_t *place)
{
    return place[0] << 8 | place[1];
}

/* The GBA version turned the memory of II and III around, eight bytes at a time.  Both ways are the same. */
static void copy_turned(uint8_t *to, const uint8_t *from, int size)
{
    for (int i = 0; i < size; i++)
        to[i] = from[i ^ 7];
}

/* ---- Phantasy Star II ------------------------------------------------------------------------------------------------------------- */

static int is_right_2(const uint8_t *save)
{
    enum { SUM = 0x39E };
    uint16_t sum = 0;

    for (int i = 0; i < SUM; i++)
        sum += save[i];
    return sum == read_16(save + SUM);
}

/* The GBA version has only the first two.  The others are behind its part of the save memory. */
static uint8_t *place_2(int number)
{
    return number < 2 ? save_memory + GBA_2 + number * SIZE_2 : save_memory + GBA_SAVE_SIZE + (number - 2) * SIZE_2;
}

/* ---- Phantasy Star III --------------------------------------------------------------------------------------------------------------
 *
 * Its saves contain addresses: tables of the five people, and which part of the story waits for the player.  In the GBA version
 * the tables begin at 0, and the parts of the story have numbers. */

enum {
    BUSY_3 = 0x01, NAME_3 = 0x02, SUM_3 = 0x10, SUMMED_3 = 0x14, END_3 = 0x7FF,
    PEOPLE_3 = 0x380, PERSON_3 = 0x80, STORY_3 = 0x604,
    TABLES_3 = 0x1E000                        /* on the original cartridge */
};

static const uint16_t parts_of_story[][2] = { /* original address, number in the GBA version */
    /* Rhys */ { 0x0818, 0x2C84 }, { 0x0836, 0x2C01 }, { 0x0880, 0x2C03 }, { 0x0894, 0x2C04 }, { 0x08B0, 0x2C05 },
    { 0x08F2, 0x2C08 }, { 0x091C, 0x2C0A }, { 0x094A, 0x2C0C }, { 0x0966, 0x2C0D }, { 0x0994, 0x2C0F }, { 0x09BA, 0x2C14 },
    { 0x09CC, 0x2C11 }, { 0x09F2, 0x2C13 }, { 0x0A3E, 0x2C15 }, { 0x0ABA, 0x2C18 }, { 0x0ACC, 0x2C19 }, { 0x0AEE, 0x2C1A },
    /* Ayn */ { 0x0B36, 0x341B }, { 0x0B7A, 0x341E }, { 0x0B96, 0x3420 }, { 0x0BA6, 0x3421 }, { 0x0BBE, 0x3422 },
    { 0x0BD6, 0x3423 },
    /* Nial */ { 0x0C06, 0x3C1C }, { 0x0C4A, 0x3C29 }, { 0x0C66, 0x3C2B },
    /* Sean */ { 0x0C96, 0x4424 }, { 0x0CC8, 0x4430 }, { 0x0CDC, 0x4431 }, { 0x0D26, 0x4432 }, { 0x0D4C, 0x4433 },
    { 0x0D5C, 0x4434 }, { 0x0D9A, 0x4436 }, { 0x0E38, 0x4437 }, { 0x0E56, 0x4438 },
    /* Crys */ { 0x0FBA, 0x4C25 }, { 0x0FEC, 0x4C40 }, { 0x105E, 0x4C41 },
    /* Adan */ { 0x10F4, 0x542C }, { 0x112A, 0x5444 }, { 0x115A, 0x5445 }, { 0x1182, 0x5446 }, { 0x1210, 0x5447 },
    /* Aron */ { 0x123E, 0x5C2D }, { 0x1278, 0x5C4A }, { 0x128C, 0x5C4B }, { 0x12C8, 0x5C4C }, { 0x1330, 0x5C4D },
    /* the end of the last four */ { 0x0E88, 0x444F }, { 0x0EA2, 0x443A }, { 0x0EBA, 0x443B }, { 0x0ECE, 0x443C },
};

static uint32_t read_32(const uint8_t *place)
{
    return (uint32_t)read_16(place) << 16 | read_16(place + 2);
}

static void write_32(uint8_t *place, uint32_t value)
{
    for (int i = 0; i < 4; i++)
        place[i] = value >> (24 - 8 * i);
}

/* A sum of all bytes and all bytes mixed with exclusive or, both of 16 bits; the lowest byte is stored first. */
static uint32_t sums_of_3(const uint8_t *save)
{
    uint16_t sum = 0, mixed = 0;

    for (int i = SUMMED_3; i < END_3; i++) {
        sum += save[i];
        mixed ^= save[i];
    }
    return (uint32_t)(sum & 255) << 24 | (uint32_t)(sum >> 8) << 16 | mixed << 8;
}

static int is_right_3(const uint8_t *save)
{
    return !save[BUSY_3] && !memcmp(save + NAME_3, "PHANTASY STAR3", 14) && read_32(save + SUM_3) == sums_of_3(save);
}

enum Form { ORIGINAL, GBA };                  /* columns of parts_of_story */

static void change_addresses_3(uint8_t *save, enum Form from, enum Form to)
{
    static const int tables[] = { 0x10, 0x54, 0x58 };                                /* in the record of a person */
    uint32_t difference = to == ORIGINAL ? TABLES_3 : -TABLES_3;

    for (int place = 0; place < 5; place++) {
        uint8_t *person = save + PEOPLE_3 + place * PERSON_3;
        if (read_32(person + tables[1]))                                             /* there is somebody */
            for (int i = 0; i < 3; i++)
                write_32(person + tables[i], read_32(person + tables[i]) + difference);
    }
    for (unsigned i = 0; i < sizeof parts_of_story / sizeof *parts_of_story; i++)
        if (read_32(save + STORY_3) == parts_of_story[i][from]) {
            write_32(save + STORY_3, parts_of_story[i][to]);
            break;
        }
    write_32(save + SUM_3, sums_of_3(save));
}

/* ---- both ways ----------------------------------------------------------------------------------------------------------------------- */

static void to_both_copies(uint8_t *place, const uint8_t *save, int size)
{
    memcpy(place, save, size);
    memcpy(place + SECOND_COPIES, save, size);
}

/* A place without a right save becomes empty. */
void saves_to_cartridge(int game, uint8_t *cartridge)
{
    uint8_t save[LARGEST];

    if (game == PHANTASY_STAR_2)
        for (int i = 0; i < SAVES_2; i++) {
            copy_turned(save, place_2(i), SIZE_2);
            if (!is_right_2(save))
                memset(save, 0, SIZE_2);
            to_both_copies(cartridge + i * SIZE_2, save, SIZE_2);
        }
    if (game == PHANTASY_STAR_3)
        for (int i = 0; i < SAVES_3; i++) {
            copy_turned(save, save_memory + GBA_3 + i * SIZE_3, SIZE_3);
            if (is_right_3(save))
                change_addresses_3(save, GBA, ORIGINAL);
            else
                memset(save, 0, SIZE_3);
            to_both_copies(cartridge + i * SIZE_3, save, SIZE_3);
        }
    if (game == PHANTASY_STAR_4)
        memcpy(cartridge, save_memory + GBA_4, GBA_4_SIZE);
}

void saves_from_cartridge(int game, const uint8_t *cartridge)
{
    uint8_t save[LARGEST];

    if (game == PHANTASY_STAR_2)
        for (int i = 0; i < SAVES_2; i++) {
            const uint8_t *primary = cartridge + i * SIZE_2;
            const uint8_t *backup = primary + SECOND_COPIES;
            /* Primary wins when both validate (including deliberate empty slots). */
            const uint8_t *chosen = is_right_2(primary) ? primary : is_right_2(backup) ? backup : NULL;
            if (chosen)
                copy_turned(place_2(i), chosen, SIZE_2);
            else
                memset(place_2(i), 0, SIZE_2);
        }
    if (game == PHANTASY_STAR_3)
        for (int i = 0; i < SAVES_3; i++) {
            const uint8_t *primary = cartridge + i * SIZE_3;
            const uint8_t *backup = primary + SECOND_COPIES;
            const uint8_t *chosen = is_right_3(primary) ? primary : is_right_3(backup) ? backup : NULL;
            if (chosen) {
                memcpy(save, chosen, SIZE_3);
                change_addresses_3(save, ORIGINAL, GBA);
                copy_turned(save_memory + GBA_3 + i * SIZE_3, save, SIZE_3);
            } else {
                memset(save_memory + GBA_3 + i * SIZE_3, 0, SIZE_3);
            }
        }
    if (game == PHANTASY_STAR_4)
        memcpy(save_memory + GBA_4, cartridge, GBA_4_SIZE);
}
