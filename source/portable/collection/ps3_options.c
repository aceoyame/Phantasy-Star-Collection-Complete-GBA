/* ps3_options.c - Phantasy Star III: what the options do in the original program.  docs/OPTIONS.md lists them.
 * See option_effects.h.  NAMES is in ps3_names.c, TUNNELS in ps3_tunnels.c. */
#include "hooks.h"
#include "megadrive_games.h"
#include "option_effects.h"
#include "ps3_effects.h"

static int option(int which)
{
    return option_value(3, which);
}

/* ---- the cartridge ---- */

/* CUT CONTENT: empty places on existing shop shelves; retain the original tables when CUT is off.  Five bytes for each shop. */
enum { SHOPS = 0x3EEBE, SHOP_PLACES = 5, SNOW_SHOP = 23 };
#define SHELF(shop, place) (SHOPS + SHOP_PLACES * (shop) + (place))

static const struct {
    u32 shelf;
    u8 thing;
} cut_things[] = {
    /* III-01: two existing unsold headgear items; same assignments as GBA. */
    { SHELF(0, 4), 0x51 }, { SHELF(9, 4), 0x5F },
    { SHELF(4, 4), 0x50 },  { SHELF(11, 4), 0x1E }, { SHELF(17, 4), 0x1A }, { SHELF(20, 3), 0x3A }, { SHELF(20, 4), 0x70 },
    { SHELF(SNOW_SHOP, 4), 0x27 }, { SHELF(28, 4), 0x32 }, { SHELF(31, 4), 0x4D },
};

/* BUG FIXES: the growth of 17 kinds of people is known for one level more than they can reach, that of Kara the warrior for five more.
 * A table of experience begins with the highest level (32 bits). */
enum { LEVEL_TABLES = 17 };
static const u32 level_tables[LEVEL_TABLES] = { 0x1E572, 0x1E622, 0x1E782, 0x1E8E2, 0x1E992, 0x1EA42, 0x1EAF2, 0x1EBF2, 0x1ECBA,
                                                0x1ED6A, 0x1EECA, 0x1EF92, 0x1F05A, 0x1F1EA, 0x1F2B2, 0x1F412, 0x1F4BE };
enum { KARA_THE_WARRIOR = 0x1F412, HER_LAST_LEVEL = 40 };

/* SNOW GEM: a shop sells it as soon as both worlds at the ends of its tunnel have been seen, and as long as nobody has one.  The game knows
 * it as a thing of the story, without a price. */
enum { SNOW_GEM_PRICE = 5000, PRICE_IN_CARTRIDGE = 0x391C6 };

static void change_cartridge(const u8 *options)
{
    for (unsigned i = 0; i < sizeof cut_things / sizeof *cut_things; i++)
        cartridge_byte(cut_things[i].shelf, options[OPT_CUT_CONTENT], cut_things[i].thing);
    for (int i = 0; i < LEVEL_TABLES; i++) {
        u32 last_byte = level_tables[i] + 3;
        int level = level_tables[i] == KARA_THE_WARRIOR ? HER_LAST_LEVEL : M68K_BYTE(original_cartridge(), last_byte) + 1;
        cartridge_byte(last_byte, options[OPT_BUG_FIXES], level);
    }
    cartridge_byte(PRICE_IN_CARTRIDGE, options[OPT3_SNOW_GEM], SNOW_GEM_PRICE >> 8);
    cartridge_byte(PRICE_IN_CARTRIDGE + 1, options[OPT3_SNOW_GEM], SNOW_GEM_PRICE & 255);
}

int ps3_somebody_has(int thing)
{
    for (int who = 0; who < PEOPLE3; who++)
        for (int i = 0; i < BAG3_PLACES && i < G16(BAG3(who)) / 2; i++)
            if (bag_item(G16(BAG3(who) + 2 + 2 * i)) == thing)
                return 1;
    return 0;
}

static void put_snow_gem_on_shelf(const u8 *options)
{
    enum { BOTH_ENDS = WORLD_FRIGIDIA | WORLD_ELYSIUM };

    if (options[OPT3_SNOW_GEM] && (WORLDS_REACHED & BOTH_ENDS) == BOTH_ENDS && !ps3_somebody_has(SNOW_GEM))
        cartridge_byte(SHELF(SNOW_SHOP, 4), 1, SNOW_GEM);
    else
        cartridge_byte(SHELF(SNOW_SHOP, 4), options[OPT_CUT_CONTENT], 0x27);
}

/* ---- battles ---- */

/* ENEMIES: the record of an enemy is complete, A0 = its place.  Only its hit points change. */
static void enemy_is_ready(void)
{
    enum { ENEMY_HP = 0x32, MOST_HP = 9999 };
    static const u8 halves[4] = { 2, 1, 3, 4 };                                        /* NORMAL, EASY, HARD, EXPERT */
    int hp = G16(A0 + ENEMY_HP), strength = option(OPT_ENEMIES);

    if (strength) {
        hp = hp * halves[strength] / 2;
        G16(A0 + ENEMY_HP) = hp < 1 ? 1 : hp > MOST_HP ? MOST_HP : hp;
    }
}

static u32 long_at(u32 address)
{
    return (u32)G16(address) << 16 | G16(address + 2);
}

static void multiply(u32 address, unsigned times, u32 most)
{
    uint64_t value = (uint64_t)long_at(address) * times;

    if (value > most)
        value = most;
    G16(address) = value >> 16;
    G16(address + 2) = value;
}

/* The battle is won, and what it brings will be told and shared out: experience at 80h of A6, Meseta at 84h.  The share of one person is a
 * 16 bit number. */
static void rewards(void)
{
    enum { EXPERIENCE = 0x80, MESETA = 0x84, MOST_FOR_ONE = 0xFFFF };
    int experience = option(OPT_EXPERIENCE), meseta = option(OPT_MESETA), alive = 0;

    for (int who = 0; who <= PARTY3_LAST && who < PEOPLE3; who++)
        alive += G16(PERSON3(who) + Q_HP) != 0;
    if (experience)
        multiply(A6 + EXPERIENCE, experience + 1, MOST_FOR_ONE * (alive ? alive : 1));
    if (meseta)
        multiply(A6 + MESETA, meseta + 1, 0xFFFFFFFF);
}

/* BUG FIXES: somebody has not enough TP for the technique that was chosen.  After the message the original program begins to carry out the
 * commands, although not all have been given; now it asks again. */
static void not_enough_tp(void)
{
    enum { WHAT_COMES_NEXT = 0xD284, ASK_FOR_COMMANDS = 0x20 };

    if (option(OPT_BUG_FIXES))
        G16(WHAT_COMES_NEXT) = ASK_FOR_COMMANDS;
}

/* ---- the map ---- */

/* BUG FIXES: nothing ever attacks on the surface of Dahlia, although there are enemies for it.  A new map is ready. */
static void map_is_ready(void)
{
    enum { MAP_DAHLIA = 500, MAP_FLAGS = 0xD004, HAS_BATTLES = 2, BACKGROUND_OF_BATTLES = 0xD028, SURFACE = 0x18 };

    if (MAP3 == MAP_DAHLIA && !(G8(MAP_FLAGS) & HAS_BATTLES) && option(OPT_BUG_FIXES)) {
        G8(MAP_FLAGS) |= HAS_BATTLES;
        G16(BACKGROUND_OF_BATTLES) = SURFACE;
    }
}

/* The game keeps the way out of a dungeon for the Escapipe.  Returns to NEXT_MAP and so on. */
enum { WAY_OUT_X = 0xD12C, WAY_OUT_Y = 0xD12E, IS_IN_DUNGEON = 0x10 };                 /* the last one in REQUESTS_STORY */

/* Somebody uses the Escapipe.  Z = it does not work here.
 * MAP WARP: it works everywhere as soon as a way out is known.
 * BUG FIXES: Rhys cannot use it to flee from the prison at the beginning of his story. */
static void escapipe(void)
{
    enum { HE_IS_FREE = 7, RHYS = 0 };

    if (option(OPT3_MAP_WARP))
        FLAG_Z = !(G16(WAY_OUT_X) | G16(WAY_OUT_Y));
    else if (option(OPT_BUG_FIXES) && GENERATION == RHYS && !STORY_FLAG(HE_IS_FREE))
        FLAG_Z = 1;
}

/* A new hero begins.  The original leaves him the way out of the dungeon in which his father was, and all things of the old story. */
static void new_generation(void)
{
    if (option(OPT_BUG_FIXES)) {
        REQUESTS_STORY &= ~IS_IN_DUNGEON;
        for (int who = 1; who <= 2; who++) {                                           /* Mieu and Wren come along */
            int count = G16(BAG3(who)) / 2, kept = 0;

            if (count > BAG3_PLACES || G16(BAG3(who)) % 2)
                continue;
            for (int i = 0; i < count; i++) {
                int word = G16(BAG3(who) + 2 + 2 * i), thing = bag_item(word);
                if (thing != 0x07 && thing != 0x3C && !(thing >= 0xA1 && thing <= 0xA8) && thing != 0xAA && thing != 0xAC)
                    G16(BAG3(who) + 2 + 2 * kept++) = word;
            }
            G16(BAG3(who)) = 2 * kept;
        }
    }
    if (option(OPT3_MAP_WARP))
        G16(WAY_OUT_X) = G16(WAY_OUT_Y) = 0;
}

/* ---- */

/* once a frame */
void ps3_options_tick(void)
{
    u8 record[OPTION_RECORD_MAX] = { 0 };

    opt_load(3, record);
    if (options_are_new(record)) {
        change_cartridge(record);
        ps3_names_into_cartridge(record[OPT3_NAMES]);
        correct_checksum();
    }
    put_snow_gem_on_shelf(record);
    ps3_names_tick();
}

const struct Hook ps3_option_hooks[] = {
    { PS3_ENEMY, enemy_is_ready },
    { PS3_REWARDS, rewards },
    { PS3_NO_TP_1, not_enough_tp },
    { PS3_NO_TP_2, not_enough_tp },
    { PS3_MAP_READY, map_is_ready },
    { PS3_ESCAPIPE, escapipe },
    { PS3_NEW_HERO, new_generation },
    { 0, 0 },
};
