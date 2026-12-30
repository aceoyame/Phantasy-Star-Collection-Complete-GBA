/* ps4_levels.c - Phantasy Star IV: a person at any level, made with the tables of the original game.  The DEBUG tools of both versions
 * use it. */
#include "ps4.h"

/* more fields of a record, see ps4.h */
enum { F_PROFESSION = 6, F_TECHNIQUES = 0x52, F_SKILLS = 0x62, F_SKILL_USES = 0x6A, TECHNIQUES = 16, SKILLS = 8 };    /* uses: now, most */

enum { BEGINNERS = 0x2A8ACA, BEGINNER_SIZE = 66 };        /* each person as the game first meets them */
enum { LEVEL_TABLES = 0x4074 };                           /* for each person: 16 bits first level, 32 bits place of the table */
enum { ROW = 22, ROW_MAX_HP = 4, ROW_MAX_TP = 6, ROW_STRENGTH = 8, ROW_MENTAL, ROW_AGILITY, ROW_DEXTERITY, ROW_TECHNIQUE, ROW_SKILL,
       ROW_USES };

static int rom16(u32 address)
{
    return P4ROM(address) << 8 | P4ROM(address + 1);
}

static u32 rom32(u32 address)
{
    return (u32)rom16(address) << 16 | (u32)rom16(address + 2);
}

int ps4_first_level(int who)
{
    return rom16(LEVEL_TABLES + 6 * who);
}

int ps4_level(int who)
{
    return p4_ram16(P4_RECORD(who) + F_LEVEL);
}

/* Is the record filled in?  The game fills it when the person first appears. */
int ps4_is_known(int who)
{
    u32 record = P4_RECORD(who), from = BEGINNERS + BEGINNER_SIZE * who;

    return ps4_level(who) >= ps4_first_level(who) && ps4_level(who) <= P4_HIGHEST_LEVEL && p4_ram16(record + F_MAX_HP) &&
           p4_ram16(record + F_PROFESSION) == rom16(from);
}

/* As somebody is at the beginning of the game. */
static void make_beginner(int who)
{
    static const u8 fields[] = { F_PROFESSION, F_PROFESSION + 1, F_LEVEL, F_LEVEL + 1, F_EXPERIENCE, F_EXPERIENCE + 1, F_EXPERIENCE + 2,
                                 F_EXPERIENCE + 3, F_MAX_HP, F_MAX_HP + 1, F_MAX_TP, F_MAX_TP + 1, F_STRENGTH, F_MENTAL, F_AGILITY,
                                 F_DEXTERITY };
    u32 from = BEGINNERS + BEGINNER_SIZE * who, record = P4_RECORD(who);

    for (int field = F_PROFESSION; field < F_END; field++)
        P4RAM(record + field) = 0;
    for (unsigned i = 0; i < sizeof fields; i++)
        P4RAM(record + fields[i]) = P4ROM(from++);
    for (int i = 0; i < P4_ELEMENTS; i++)
        P4RAM(record + F_ELEMENTS + 2 * i + 1) = P4ROM(from++);
    for (int i = 0; i < P4_WORN_PLACES; i++)
        P4RAM(record + F_WORN + i) = P4ROM(from++);
    for (int i = 0; i < TECHNIQUES; i++)
        P4RAM(record + F_TECHNIQUES + i) = P4ROM(from++);
    for (int i = 0; i < SKILLS; i++)
        P4RAM(record + F_SKILLS + i) = P4ROM(from++);
    for (int i = 0; i < SKILLS; i++)
        P4RAM(record + F_SKILL_USES + 2 * i) = P4RAM(record + F_SKILL_USES + 2 * i + 1) = P4ROM(from++);
}

/* Puts it into the first empty place, unless it is in the list already. */
static void learn(u32 list, int places, int what)
{
    for (int i = 0; what && i < places; i++) {
        if (P4RAM(list + i) == what)
            return;
        if (!P4RAM(list + i)) {
            P4RAM(list + i) = what;
            return;
        }
    }
}

/* Five abilities come from events of the story, not from levels, at these places in the lists (the game's events put them
 * there).  A person brought to level 60 or higher here gets them, and keeps them when the level goes down again. */
static const struct { u8 who, list, place, what; } STORY[] = {
    { 0, F_TECHNIQUES, 15, 16 },        /* Chaz: Megid */
    { 6, F_SKILLS, 5, 17 },             /* Demi: Phonon */
    { 7, F_SKILLS, 4, 32 },             /* Wren: Hijammer */
    { 7, F_SKILLS, 5, 14 },             /* Wren: Burst Roc */
    { 7, F_SKILLS, 6, 15 },             /* Wren: Posibolt */
};
enum { STORY_COUNT = sizeof STORY / sizeof STORY[0], STORY_LEVEL = 60 };

static int places_in(int list)
{
    return list == F_SKILLS ? SKILLS : TECHNIQUES;
}

/* Which of them the person has, one bit for each line of STORY. */
static int story_had(int who)
{
    int had = 0;

    for (int n = 0; n < STORY_COUNT; n++)
        for (int i = 0; STORY[n].who == who && i < places_in(STORY[n].list); i++)
            if (P4RAM(P4_RECORD(who) + STORY[n].list + i) == STORY[n].what)
                had |= 1 << n;
    return had;
}

static void story_give(int who, int had)
{
    for (int n = 0; n < STORY_COUNT; n++) {
        u32 list = P4_RECORD(who) + STORY[n].list;

        if (STORY[n].who != who || (!(had >> n & 1) && ps4_level(who) < STORY_LEVEL) || (story_had(who) >> n & 1))
            continue;
        if (!P4RAM(list + STORY[n].place))
            P4RAM(list + STORY[n].place) = STORY[n].what;
        else
            learn(list, places_in(STORY[n].list), STORY[n].what);
    }
}

/* What the game does after a battle, once for every level. */
static void go_up(int who, int wanted)
{
    u32 record = P4_RECORD(who), table = rom32(LEVEL_TABLES + 6 * who + 2);

    for (int level = ps4_level(who) + 1; level <= wanted; level++) {
        u32 row = table + ROW * (level - ps4_first_level(who) - 1);

        p4_set_ram16(record + F_LEVEL, level);
        for (int i = 0; i < 4; i++)
            P4RAM(record + F_EXPERIENCE + i) = P4ROM(row + i);
        p4_set_ram16(record + F_MAX_HP, rom16(row + ROW_MAX_HP));
        p4_set_ram16(record + F_MAX_TP, rom16(row + ROW_MAX_TP));
        P4RAM(record + F_STRENGTH) = P4ROM(row + ROW_STRENGTH);
        P4RAM(record + F_MENTAL) = P4ROM(row + ROW_MENTAL);
        P4RAM(record + F_AGILITY) = P4ROM(row + ROW_AGILITY);
        P4RAM(record + F_DEXTERITY) = P4ROM(row + ROW_DEXTERITY);
        learn(record + F_TECHNIQUES, TECHNIQUES, P4ROM(row + ROW_TECHNIQUE));
        learn(record + F_SKILLS, SKILLS, P4ROM(row + ROW_SKILL));
        for (int i = 0; i < SKILLS; i++)
            P4RAM(record + F_SKILL_USES + 2 * i) = P4RAM(record + F_SKILL_USES + 2 * i + 1) = P4ROM(row + ROW_USES + i);
    }
}

static int in_range(int who, int level)
{
    if (level < ps4_first_level(who))
        return ps4_first_level(who);
    return level > P4_HIGHEST_LEVEL ? P4_HIGHEST_LEVEL : level;
}

void ps4_new_person(int who, int level)
{
    make_beginner(who);
    go_up(who, in_range(who, level));
    story_give(who, 0);
    ps4_finish_person(P4_RECORD(who));
}

/* Another level for somebody the game knows already: what is worn stays. */
void ps4_change_level(int who, int level)
{
    u32 record = P4_RECORD(who);

    if (!ps4_is_known(who)) {
        ps4_new_person(who, level);
        return;
    }
    level = in_range(who, level);
    int had = story_had(who);
    if (level < ps4_level(who)) {                         /* downwards: from the beginning again */
        u8 worn[P4_WORN_PLACES];
        for (int i = 0; i < P4_WORN_PLACES; i++)
            worn[i] = P4RAM(record + F_WORN + i);
        make_beginner(who);
        for (int i = 0; i < P4_WORN_PLACES; i++)
            P4RAM(record + F_WORN + i) = worn[i];
    }
    go_up(who, level);
    story_give(who, had);
    ps4_finish_person(record);
}

void ps4_restore_party(void)
{
    for (int place = 0; place < P4_PARTY_PLACES && P4RAM(P4_PARTY + place) != P4_NOBODY; place++) {
        u32 record = P4_RECORD(P4RAM(P4_PARTY + place));

        p4_set_ram16(record + F_STATE, 0);
        p4_set_ram16(record + F_HP, p4_ram16(record + F_MAX_HP));
        p4_set_ram16(record + F_TP, p4_ram16(record + F_MAX_TP));
        for (int i = 0; i < SKILLS; i++)
            P4RAM(record + F_SKILL_USES + 2 * i) = P4RAM(record + F_SKILL_USES + 2 * i + 1);
    }
}

void ps4_set_party(const u8 *people)
{
    int count = 0;

    for (int place = 0; place < P4_PARTY_PLACES; place++)
        if (people[place] != P4_NOBODY)
            P4RAM(P4_PARTY + count++) = people[place];
    for (int place = count; place < P4_PARTY_PLACES; place++)
        P4RAM(P4_PARTY + place) = P4_NOBODY;
#ifndef PORTABLE
    R8(0x02028F79) = (1 << count) - 1;                   /* the port's own note of who is there, one bit each */
#endif
}

/* The ready-made teams of the PARTY page, all at level 60, for testing: five members, four, three, two and one.  The first is
 * the team of the earlier releases.  The first three can do all fourteen combination attacks between them, and every person is
 * in at least one team.  What somebody wears stays. */
enum { __ = P4_NOBODY };
static const u8 READY[PS4_READY_TEAMS][P4_PARTY_PLACES] = {
    { 0, 5, 3, 6, 9 },          /* Chaz, Rika, Rune, Demi, Kyra */
    { 0, 5, 3, 7, 8 },          /* Chaz, Rika, Rune, Wren, Raja */
    { 0, 1, 2, 3, 5 },          /* Chaz, Alys, Hahn, Rune, Rika */
    { 0, 4, 7, 10, __ },        /* Chaz, Gryz, Wren, Seth */
    { 0, 1, 2, __, __ },        /* Chaz, Alys, Hahn */
    { 0, 1, __, __, __ },       /* Chaz, Alys */
    { 0, __, __, __, __ },      /* Chaz */
};

void ps4_ready_team(int which)
{
    for (int place = 0; place < P4_PARTY_PLACES; place++)
        if (READY[which][place] != P4_NOBODY)
            ps4_change_level(READY[which][place], 60);
    ps4_set_party(READY[which]);
}
