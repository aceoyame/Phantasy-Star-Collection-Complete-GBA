/* ps4_travel.c - Phantasy Star IV, DEBUG: WARP and MUSIC.  WARP asks for the region, the town or dungeon, and the part of it. */
#include "ps4.h"
#include "ps4_ui.h"

/* map: bits 0 to 9; bits 10 on: the direction in which the party looks.  x and y in units of 16 dots. */
struct Place { const char *name; u16 map_and_facing; u8 x, y; };

#include "ps4_places.h"

/* ---- WARP ---- */

static int choose_part(const struct Group *group)
{
    struct Ps4Row rows[MOST_ROWS];
    int row = 0;

    if (group->count > 1) {
        for (int i = 0; i < group->count; i++)
            rows[i] = (struct Ps4Row){ places[group->first + i].name, HELP("The party goes there."), 0 };
        row = ps4_list(group->name, rows, group->count, 0);
        if (row < 0)
            return 0;
    }
    const struct Place *place = &places[group->first + row];
    ps4_go_to_map(place->map_and_facing & 0x3FF, 2 * place->x, 2 * place->y, place->map_and_facing >> 10);
    return 1;
}

static int choose_place(const struct Region *region)
{
    struct Ps4Row rows[MOST_ROWS];
    int row = 0;

    for (int i = 0; i < region->count; i++)
        rows[i] = (struct Ps4Row){ groups[region->first + i].name, region->row.help1, region->row.help2 };
    while ((row = ps4_list(region->row.name, rows, region->count, row)) >= 0)
        if (choose_part(&groups[region->first + row]))
            return 1;
    return 0;
}

/* Returns 1 if the party is on its way. */
int ps4_warp(void)
{
    struct Ps4Row rows[REGIONS];
    int row = 0;

    for (int i = 0; i < REGIONS; i++)
        rows[i] = regions[i].row;
    while ((row = ps4_list("WARP", rows, REGIONS, row)) >= 0)
        if (choose_place(&regions[row]))
            return 1;
    return 0;
}

/* ---- MUSIC ---- */

enum { FIRST_TRACK = 0x81, TRACKS = 52 };

/* The names that the source of the original gives its music, in the order of the numbers. */
static const char *const track_names[TRACKS] = {
    "TONOE DE PON", "INN", "MOTAVIA VILLAGE", "MOTAVIA TOWN", "ORGANIC BEAT", "DEZOLIS TOWN 1", "NOW ON SALE", "BEHIND THE CIRCUIT",
    "MACHINE CENTER", "IN THE CAVE", "WINNERS", "FIELD MOTAVIA", "LAND MASTER", "REQUIEM FOR LUTZ", "MEET THEM HEAD ON", "RYKROS FIELD",
    "DUNGEON 1", "FAL", "TEMPLE NGANGBIUS", "THRAY", "DEFEAT AT A BLOW", "CYBERNETIC CARNIVAL", "TERRIBLE SIGHT", "EDGE OF DARKNESS",
    "DEZOLIS FIELD 1", "TOWER", "TAKE OFF LANDALE", "DEZOLIS TOWN 2", "DEZOLIS FIELD 2", "A HAPPY SETTLEMENT", "SUSPICION",
    "THE KING OF TERRORS", "THE AGE OF FABLES", "ABYSS", "ENEMY APPEARANCE", "HER LAST BREATH", "PAIN", "JIJY NO RAG", "DUNGEON 2 AGAIN",
    "THE BLACK BLOOD", "RED ALERT", "LAUGHTER", "MYSTERY", "END OF THE MILLENNIUM", "EXPLOSION", "STAFF ROLL", "PROMISING FUTURE 1",
    "PAO PAO", "DUNGEON 2", "PROMISING FUTURE 2", "DEZOLIS DE DON", "OOZE"
};

void ps4_music_test(void)
{
    struct Ps4Row rows[TRACKS];
    int row = 0, before = ps4_music_now();

    for (int i = 0; i < TRACKS; i++)
        rows[i] = (struct Ps4Row){ track_names[i], HELP("A plays it, B goes back."), 0 };
    while ((row = ps4_list("MUSIC", rows, TRACKS, row)) >= 0)
        ps4_play_music(FIRST_TRACK + row);
    if (before >= FIRST_TRACK && before < FIRST_TRACK + TRACKS)
        ps4_play_music(before);
}
