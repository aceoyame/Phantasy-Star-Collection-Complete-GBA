/* ps3_tunnels.c - Phantasy Star III: the options TUNNELS and SNOW GEM, six passages between the worlds that the original left closed.
 *
 * The original has their doors on both sides, sealed for ever, and also the maps of their insides, which nothing leads to.  Each of these
 * is a copy of the inside of another passage and still has the exits of that one.  So this file does four things:
 *     - a sealed door opens and leads to the inside of its tunnel,
 *     - the exits of the inside lead to the two worlds of the tunnel,
 *     - in there the party meets enemies of a chosen place (the copies have no useful list of their own),
 *     - it remembers which worlds have been seen, because a tunnel opens when both ends are known.
 * The tables are those of the GBA version at 093865AC and 0938661C. */
#include "../megadrive/megadrive.h"
#include "hooks.h"
#include "megadrive_games.h"
#include "option_effects.h"
#include "ps3_effects.h"

struct Arrival {
    u16 x, y;                                 /* where the hero stands, in dots */
    u8 view_x, view_y;                        /* upper left corner of the picture, in tiles of 32 dots */
};

/* The insides, by the passage of which they are copies.  Each has two sides. */
enum Copy { OF_LANDEN_ARIDIA, OF_ARIDIA_DRACONIA, OF_LANDEN_AQUATICA, OF_ARIDIA_AQUATICA };
static const struct Side {
    struct Arrival arrival;                   /* inside, when the party comes from here */
    u16 exit_map, exit_x, exit_y;             /* to where the exit on this side leads in the copied passage */
} insides[][2] = {
    [OF_LANDEN_ARIDIA] = { { { 208, 344, 0, 2 }, 0, 2544, 1304 }, { { 1520, 728, 37, 15 }, 2, 816, 536 } },
    [OF_ARIDIA_DRACONIA] = { { { 176, 568, 0, 9 }, 2, 3056, 832 }, { { 1584, 440, 38, 5 }, 6, 208, 992 } },
    [OF_LANDEN_AQUATICA] = { { { 176, 512, 0, 8 }, 0, 3056, 744 }, { { 1552, 512, 37, 8 }, 4, 272, 720 } },
    [OF_ARIDIA_AQUATICA] = { { { 176, 768, 0, 14 }, 2, 2320, 440 }, { { 1552, 256, 37, 0 }, 4, 784, 1312 } },
};

static const struct Tunnel {
    struct {
        u16 map;                              /* of the world */
        struct Arrival arrival;               /* in front of the door */
    } end[2];
    u16 inside;                               /* map */
    enum Copy copy;
    struct {
        u16 map, x, y;                        /* a place in one of the worlds: the enemies of this place live in the tunnel, too */
    } enemies;
} tunnels[] = {
    { { { 12, { 2352, 1440, 65, 37 } }, { 10, { 1072, 384, 25, 2 } } }, 512, OF_LANDEN_ARIDIA, { 10, 1056, 336 } },
    { { { 12, { 3056, 728, 86, 15 } }, { 2, { 240, 888, 0, 20 } } }, 510, OF_LANDEN_ARIDIA, { 12, 3040, 688 } },
    { { { 4, { 2304, 1552, 64, 40 } }, { 6, { 1088, 384, 26, 4 } } }, 592, OF_ARIDIA_DRACONIA, { 6, 1056, 320 } },
    { { { 2, { 2320, 1536, 64, 40 } }, { 8, { 736, 512, 15, 8 } } }, 140, OF_LANDEN_AQUATICA, { 8, 736, 448 } },
    { { { 6, { 976, 1536, 22, 40 } }, { 8, { 2544, 512, 71, 8 } } }, 142, OF_LANDEN_AQUATICA, { 8, 2528, 448 } },
    { { { 10, { 2992, 672, 84, 12 } }, { 8, { 272, 800, 0, 15 } } }, 144, OF_ARIDIA_AQUATICA, { 8, 256, 704 } },
};
enum { TUNNELS = sizeof tunnels / sizeof *tunnels };

/* Some worlds have other maps in later generations. */
static int world_of(int map)
{
    switch (map) {
    case 2: case 486: case 490:           return WORLD_ARIDIA;
    case 4: case 14: case 484: case 888:  return WORLD_AQUATICA;
    case 6:                               return WORLD_DRACONIA;
    case 8:                               return WORLD_TERMINUS;
    case 10:                              return WORLD_FRIGIDIA;
    case 12:                              return WORLD_ELYSIUM;
    default:                              return 0;
    }
}

static const struct Tunnel *tunnel_with_inside(int map)
{
    for (int i = 0; i < TUNNELS; i++)
        if (tunnels[i].inside == map)
            return &tunnels[i];
    return 0;
}

/* ---- doors ---- */

/* fields of a door, seen from A5 */
enum { DOOR_MAP = 0x20, DOOR_X = 0x22, DOOR_Y = 0x24, DOOR_VIEW_X = 0x2C, DOOR_VIEW_Y = 0x2D, DOOR_STONE = 0x2E };
enum { NO_STONE = 1 };                        /* in DOOR_STONE: the original has nothing that opens this door */

static int is_open(int here, int there)
{
    if ((here | there) == (WORLD_FRIGIDIA | WORLD_ELYSIUM))
        return option_value(3, OPT3_SNOW_GEM) && ps3_somebody_has(SNOW_GEM);
    return option_value(3, OPT3_TUNNELS) && (WORLDS_REACHED & here) && (WORLDS_REACHED & there);
}

/* A door comes into view, A5 = the door.  Z = its stone has not been found, so it stays closed. */
static void door(void)
{
    int here = world_of(MAP3), there = world_of(G16(A5 + DOOR_MAP));

    if (G16(A5 + DOOR_STONE) != NO_STONE || !here || !there || !is_open(here, there))
        return;
    FLAG_Z = 0;
    for (int i = 0; i < TUNNELS; i++)
        for (int side = 0; side < 2; side++)
            if (world_of(tunnels[i].end[side].map) == here && world_of(tunnels[i].end[!side].map) == there) {
                const struct Arrival *arrival = &insides[tunnels[i].copy][side].arrival;
                G16(A5 + DOOR_MAP) = tunnels[i].inside;
                G16(A5 + DOOR_X) = arrival->x;
                G16(A5 + DOOR_Y) = arrival->y;
                G8(A5 + DOOR_VIEW_X) = arrival->view_x;
                G8(A5 + DOOR_VIEW_Y) = arrival->view_y;
            }
}

/* The party has gone through a door, and the game says which stone did it: "The ... glows and you are inside!"  The names of the two
 * things that open the tunnels need their own article, so the text loses the one that it has. */
static void door_was_used(void)
{
    enum { TEXT = 0x28738, ARTICLE = 4, TEXT_LENGTH = 34, NAME_IN_TEXT = 0xD480, END_OF_TEXT = 0xFC, ELYSIUM_FRIGIDIA = 512 };
    int inside = G16(A5 + DOOR_MAP), is_tunnel = G16(A5 + DOOR_STONE) == NO_STONE && tunnel_with_inside(inside);
    const char *name = inside == ELYSIUM_FRIGIDIA ? "The Snow Gem" : ps3_names_are_japanese() ? "Laia's Pendant" : "Laya's Pendant";

    for (int i = 0; i < TEXT_LENGTH - ARTICLE; i++)
        cartridge_byte(TEXT + i, is_tunnel, M68K_BYTE(original_cartridge(), TEXT + ARTICLE + i));
    if (!is_tunnel)
        return;
    WORLDS_REACHED |= TUNNEL_WAS_USED;
    for (int i = 0; !i || name[i - 1]; i++)
        md.extra_ram[i] = name[i] ? name[i] : END_OF_TEXT;
    G16(NAME_IN_TEXT) = MD_EXTRA_RAM >> 16;
    G16(NAME_IN_TEXT + 2) = MD_EXTRA_RAM & 0xFFFF;
}

/* ---- maps ---- */

/* The party goes from MAP3 to NEXT_MAP. */
static void next_map(void)
{
    const struct Tunnel *tunnel = tunnel_with_inside(MAP3);

    for (int side = 0; tunnel && side < 2; side++) {
        const struct Side *inside = &insides[tunnel->copy][side];
        if (NEXT_MAP == inside->exit_map && NEXT_X == inside->exit_x && NEXT_Y == inside->exit_y) {
            const struct Arrival *arrival = &tunnel->end[side].arrival;
            NEXT_MAP = tunnel->end[side].map;
            NEXT_X = arrival->x;
            NEXT_Y = arrival->y;
            NEXT_VIEW_X = arrival->view_x;
            NEXT_VIEW_Y = arrival->view_y;
            break;
        }
    }
    WORLDS_REACHED |= world_of(NEXT_MAP);
}

/* A battle begins, and the game looks up the enemies that live here, first the list of the map D0, then the place in it: D0 and D1 = where
 * the party is, D2 = width of the map. */
static const struct Tunnel *tunnel_of_battle(void)
{
    enum { MAP_OF_BATTLE = 0x18 };

    return WORLDS_REACHED & TUNNEL_WAS_USED ? tunnel_with_inside(G16(A6 + MAP_OF_BATTLE)) : 0;
}

static void map_of_enemies(void)
{
    if (tunnel_of_battle())
        D0W = tunnel_of_battle()->enemies.map;
}

static void place_of_enemies(void)
{
    enum { BORDER = 0x80, WIDTH_OF_WORLD = 0x60 };
    const struct Tunnel *tunnel = tunnel_of_battle();

    if (tunnel) {
        D0W = tunnel->enemies.x - BORDER;
        D1W = tunnel->enemies.y - BORDER;
        D2W = WIDTH_OF_WORLD;
    }
}

const struct Hook ps3_tunnel_hooks[] = {
    { PS3_DOOR, door },
    { PS3_DOOR_USED, door_was_used },
    { PS3_NEXT_MAP, next_map },
    { PS3_ENEMIES_OF_MAP, map_of_enemies },
    { PS3_ENEMIES_OF_PLACE, place_of_enemies },
    { 0, 0 },
};
