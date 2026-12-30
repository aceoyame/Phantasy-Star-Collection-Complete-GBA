/* ps4_party.c - Phantasy Star IV: the PARTY page of the DEBUG list.  Five places: who stands in each, and at which level.
 * LEFT and RIGHT change the level (hold them to run), A chooses the person, B goes back. */
#include "ps4.h"
#include "ps4_page.h"
#include "ps4_ui.h"
#include "ui.h"

enum { ROW_HEAL = P4_PARTY_PLACES, ROW_TEAM, ROWS };
enum { LEFT = 16, TOP = 2, RIGHT = 224, TITLE_Y = TOP + 8, FIRST_Y = TITLE_Y + 17, STEP = 12, CURSOR_X = 26, NAME_X = 40, LEVEL_X = 112,
       HP_X = 160 };
enum { REPEAT_FIRST = 16, REPEAT_NEXT = 1 };              /* frames, on top of the time that drawing takes */
enum { NAME_ROOM = 8 };
enum { CODE_A = 1, CODE_SMALL_A = 57 };                   /* the game's letters; FE ends a name */

static const struct Ps4Row people[P4_PEOPLE + 1] = {
    { "Chaz", HELP("A young hunter who fights"), HELP("with blades.") },
    { "Alys", HELP("The best hunter there is."), HELP("She throws slashers.") },
    { "Hahn", HELP("A scholar from Piata."), HELP("Knives and techniques.") },
    { "Rune", HELP("A wizard with strong"), HELP("magic and skills.") },
    { "Gryz", HELP("A Motavian warrior with"), HELP("a heavy axe.") },
    { "Rika", HELP("A Numan with claws, who"), HELP("can also heal.") },
    { "Demi", HELP("An android with guns and"), HELP("skills of her own.") },
    { "Wren", HELP("An old android. Big guns"), HELP("and great strength.") },
    { "Raja", HELP("A priest of Dezolis. He"), HELP("heals and revives.") },
    { "Kyra", HELP("A Dezolian esper with"), HELP("slashers and spells.") },
    { "Seth", HELP("A quiet man who joins"), HELP("for a while.") },
    { "Nobody", HELP("Leaves this place empty."), 0 },
};

/* The name that the game knows them by: the record begins with it. */
static const char *name_of(int who, char *out)
{
    u32 record = P4_RECORD(who);
    int length = 0;

    if (ps4_is_known(who))
        for (; length < NAME_ROOM - 1; length++) {
            int code = P4RAM(record + length);
            if (code >= CODE_A && code < CODE_A + 26)
                out[length] = 'A' + code - CODE_A;
            else if (code >= CODE_SMALL_A && code < CODE_SMALL_A + 26)
                out[length] = 'a' + code - CODE_SMALL_A;
            else
                break;
        }
    if (!length)
        return people[who].name;
    out[length] = 0;
    return out;
}

static void draw_person(int who, int y)
{
    char name[NAME_ROOM], text[12];

    DRAW_TEXT(NAME_X, y, name_of(who, name), TEXT_NORMAL);
    fmt_dec(fmt_str(text, "LV "), ps4_level(who), 2);
    DRAW_TEXT(LEVEL_X, y, text, TEXT_NORMAL);
    fmt_dec(fmt_str(text, "HP "), p4_ram16(P4_RECORD(who) + F_MAX_HP), 3);
    DRAW_TEXT(HP_X, y, text, TEXT_NORMAL);
}

static void draw(const u8 *party, int row)
{
    ps4_window(LEFT, TOP, RIGHT, FIRST_Y + STEP * ROWS + 4);
    DRAW_TEXT(LEFT + 12, TITLE_Y, "PARTY", TEXT_BRIGHT);
    for (int i = 0; i < ROWS; i++) {
        int y = FIRST_Y + STEP * i;
        if (i == row)
            DRAW_CURSOR(CURSOR_X, y);
        if (i == ROW_HEAL)
            DRAW_TEXT(NAME_X, y, "HEAL EVERYONE", TEXT_NORMAL);
        else if (i == ROW_TEAM)
            DRAW_TEXT(NAME_X, y, "READY TEAMS", TEXT_NORMAL);
        else if (party[i] >= P4_PEOPLE)
            DRAW_TEXT(NAME_X, y, "-", TEXT_DIM);
        else
            draw_person(party[i], y);
    }
    if (row == ROW_HEAL)
        ps4_draw_help(HELP("Everyone is well, with"), HELP("full HP, TP and skills."));
    else if (row == ROW_TEAM)
        ps4_draw_help(HELP("Teams made ready for"), HELP("testing, all at level 60."));
    else if (party[row] >= P4_PEOPLE)
        ps4_draw_help(HELP("A: choose somebody."), 0);
    else
        ps4_draw_help(HELP("LEFT and RIGHT: level."), HELP("A: who stands here."));
    PAGE_SHOW();
}

/* The next press.  A LEFT or RIGHT that is held comes again and again, so that a level can be run through.  (The game's own routine
 * waits for a new press; the portable version's repeats by itself.) */
static u32 next_press(u8 *held, int *wait)
{
#ifdef PORTABLE
    u32 keys;

    (void)wait;
    do
        keys = NEXT_KEYS(held);
    while (!keys);
    return keys;
#else
    enum { SOUND_WANTED = 0x0200500A, SOUND_OF_CURSOR = 0xF2, SOUND_OF_CHOICE = 0xF3, PLAY_SOUND = 0x08866600 };

    for (;;) {
        WAIT_FRAME();
        u32 now = HELD_KEYS(), keys = now & ~*held;
        *held = now;
        if (keys) {
            *wait = REPEAT_FIRST;
            R8(SOUND_WANTED) = keys & (KEY_FIRST_BUTTON - 1) ? SOUND_OF_CURSOR : SOUND_OF_CHOICE;
            ((void (*)(void))PLAY_SOUND)();
            return keys;
        }
        keys = now & (KEY_PAGE_BACK | KEY_PAGE_ON);
        if (keys && --*wait <= 0) {
            *wait = REPEAT_NEXT;
            return keys;
        }
    }
#endif
}

static void choose(u8 *party, int place)
{
    struct Ps4Row rows[P4_PEOPLE + 1];
    char names[P4_PEOPLE][NAME_ROOM];

    for (int who = 0; who < P4_PEOPLE; who++) {
        rows[who] = people[who];
        rows[who].name = name_of(who, names[who]);
    }
    rows[P4_PEOPLE] = people[P4_PEOPLE];

    int who = ps4_list("WHO?", rows, P4_PEOPLE + 1, party[place] < P4_PEOPLE ? party[place] : 0);
    if (who < 0)
        return;
    if (who == P4_PEOPLE) {
        int others = 0;
        for (int i = 0; i < P4_PARTY_PLACES; i++)
            others += i != place && party[i] != P4_NOBODY;
        if (!others) {
            ps4_say(HELP("Somebody has to stay."), 0);
            return;
        }
        who = P4_NOBODY;
    } else {
        for (int i = 0; i < P4_PARTY_PLACES; i++)          /* everybody is there once: the two change places */
            if (i != place && party[i] == who)
                party[i] = party[place];
        /* somebody new joins at the leader's level, or keeps a higher one */
        int leader = party[0] < P4_PEOPLE ? ps4_level(party[0]) : 1;
        if (!ps4_is_known(who))
            ps4_new_person(who, leader);
        else if (ps4_level(who) < leader)
            ps4_change_level(who, leader);
    }
    party[place] = who;
    ps4_set_party(party);
}

static void ready_team(void)
{
    static const struct Ps4Row teams[PS4_READY_TEAMS] = {
        { "LEVEL 60 PARTY", HELP("Chaz Rika Rune Demi Kyra"), HELP("The earlier debug team.") },
        { "LAST BATTLE", HELP("Chaz Rika Rune Wren Raja"), HELP("For Destruction and more.") },
        { "FIRST FRIENDS", HELP("Chaz Alys Hahn Rune Rika"), HELP("Paladin Blow, Holocaust.") },
        { "FOUR", HELP("Chaz, Gryz, Wren, Seth."), 0 },
        { "THREE", HELP("Chaz, Alys, Hahn."), 0 },
        { "TWO", HELP("Chaz and Alys."), 0 },
        { "CHAZ ALONE", HELP("A party of one."), 0 },
    };
    int which = ps4_list("TEAM AT LV 60", teams, PS4_READY_TEAMS, 0);

    if (which >= 0)
        ps4_ready_team(which);
}

void ps4_party_page(void)
{
    u8 party[P4_PARTY_PLACES], held = 0;
    int row = 0, repeat = 0;

    ps4_wait_for_release();
    PAGE_BEGIN();
    for (;;) {
        for (int i = 0; i < P4_PARTY_PLACES; i++)
            party[i] = P4RAM(P4_PARTY + i);
        draw(party, row);

        u32 keys = next_press(&held, &repeat);

        if (keys & KEY_UP) {
            row = row ? row - 1 : ROWS - 1;
        } else if (keys & KEY_DOWN) {
            row = row + 1 < ROWS ? row + 1 : 0;
        } else if (keys & (KEY_PAGE_BACK | KEY_PAGE_ON)) {
            if (row < P4_PARTY_PLACES && party[row] < P4_PEOPLE)
                ps4_change_level(party[row], ps4_level(party[row]) + (keys & KEY_PAGE_ON ? 1 : -1));
        } else if (keys & KEY_ACCEPT) {
            if (row == ROW_HEAL) {
                ps4_restore_party();
                ps4_say(HELP("Everyone is well again."), 0);
            } else if (row == ROW_TEAM) {
                ready_team();
            } else {
                choose(party, row);
            }
            ps4_wait_for_release();
            PAGE_BEGIN();
            held = 0;
        } else {
            ps4_wait_for_release();
            return;
        }
    }
}
