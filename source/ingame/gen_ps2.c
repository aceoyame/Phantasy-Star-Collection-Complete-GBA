/* gen_ps2.c - Phantasy Star II, Script: Generations: talks of the party, scenes on the way, and tasks for those who stay at home.
 *
 * Generation:2 lets the party talk at any time, tells more about everybody who joins, and gives those at home something to do:
 * they train, or they make things, and what they make depends on who they are.  The script is new, see generations_ps2.txt. */
#include "ui.h"
#include "scene.h"
#include "ps2.h"
#include "ps2_nei.h"
#include "generations.h"
#include "dungeon_map.h"                                  /* L opens the map in a dungeon, and the talk elsewhere */

/* ---- what has to be remembered: 16 bytes of the story area that the game saves and never uses ---- */

#define NOTE(field) G8(0xC7F0u + (field))
enum NoteField {
    NOTE_MARK,
    NOTE_SEEN,                                            /* SEEN_BYTES, one bit for each talk */
    NOTE_TASK = NOTE_SEEN + SEEN_BYTES,                   /* enum Task */
    NOTE_BATTLES,                                         /* since the task was given */
    NOTE_EXPERIENCE,                                      /* of the hero at that moment, 3 bytes */
    NOTE_MORE_SEEN = NOTE_EXPERIENCE + 3,                 /* three bytes: the talks from number 56 on */
    NOTE_SIZE = 16
};
enum { MARK = 0xA7 };
enum Task { TASK_NONE, TASK_MAKE, TASK_TRAIN, TASK_REST };

/* A new game has no notes, and gets none as long as the option is off. */
void gen2_forget(void)
{
    for (int i = 0; i < NOTE_SIZE; i++)
        NOTE(i) = 0;
}

static void open_notes(void)
{
    if (NOTE(NOTE_MARK) != MARK) {
        gen2_forget();
        NOTE(NOTE_MARK) = MARK;
    }
}

static int seen_byte(int talk)
{
    return talk < MOST_SEEN ? NOTE_SEEN + (talk >> 3) : NOTE_MORE_SEEN + ((talk - MOST_SEEN) >> 3);
}

static int is_seen(int talk)
{
    return NOTE(seen_byte(talk)) >> (talk & 7) & 1;
}

/* ---- what has to be remembered while the game runs ---- */

struct Now {
    u32 mark;
    u8 is_in_battle, party, was_home;
    u8 l_is_held, wait_for_talk;                          /* frames that L is remembered while somebody takes a step */
    s16 scene_place;                                      /* one scene in each place, then a walk */
    u32 events_told;                                      /* a scene in front of a text comes once, not each time the text is asked for */
    u8 nei_turn;                                          /* she and the goal take turns when nothing is new */
    u8 asked_again;                                       /* how often the same person was asked in a row */
    u16 last_words;                                       /* the text of the game for which he said something */
};
#ifdef PORTABLE
#define now (*(struct Now *)MEM(0x0203DF00))              /* the place that link_generations.ld gives it; a stored state has it, too */
#else
static struct Now now;
#endif
enum { NOW_MARK = 0x324E4547 };

/* ---- how far the story is ---- */

#define STORY(flag) G8(0xC700u + (flag))
enum StoryFlag {
    ARIMA_SEEN = 0x05, AUKBA_SEEN = 0x0A, ZOSA_SEEN = 0x0B, RYUON_SEEN = 0x0C,
    DARUM_IS_GONE = 0x15, SCOOTER = 0x16, RECORDER_READ = 0x22,
    DAM_1 = 0x2D, DAM_2 = 0x2F, DAM_3 = 0x31, DAM_4 = 0x33,
    SENT_TO_THE_DAMS = 0x36, GAIRA_FELL = 0x3E, FREE_AGAIN = 0x3F, LUTZ_MET = 0x43, ALL_ARMS = 0x44
};

static int gen2_stage(void)
{
    if (STORY(ALL_ARMS))
        return 11;
    if (STORY(LUTZ_MET))
        return 10;
    if (STORY(AUKBA_SEEN) | STORY(ZOSA_SEEN) | STORY(RYUON_SEEN))
        return 9;
    if (STORY(GAIRA_FELL) | STORY(FREE_AGAIN))
        return 8;
    if (STORY(DAM_1) && STORY(DAM_2) && STORY(DAM_3) && STORY(DAM_4))
        return 7;
    if (CLIMATROL_OVER)
        return STORY(SENT_TO_THE_DAMS) ? 6 : 5;
    return STORY(SCOOTER) ? 4 : STORY(RECORDER_READ) ? 3 : STORY(DARUM_IS_GONE) ? 2 : STORY(ARIMA_SEEN) != 0;
}

static int party_mask(void)
{
    int mask = 0;

    for (int place = 0; place <= PARTY_LAST && place < BIGGEST_PARTY; place++)
        mask |= 1 << (PARTY(place) & 7);
    return mask;
}

/* somebody in the party carries it */
static int is_carried(int thing)
{
    for (int place = 0; place <= PARTY_LAST && place < BIGGEST_PARTY; place++) {
        u32 person = PERSON(PARTY(place) & 7);
        for (int i = 0; i < G8(person + P_THING_COUNT) && i < THING_PLACES; i++)
            if ((G8(person + P_THINGS + i) & ITEM_MASK) == thing)
                return 1;
    }
    return 0;
}

/* who has a free hand, -1 = nobody */
static int who_can_take(void)
{
    for (int place = 0; place <= PARTY_LAST && place < BIGGEST_PARTY; place++)
        if (G8(PERSON(PARTY(place) & 7) + P_THING_COUNT) < THING_PLACES)
            return PARTY(place) & 7;
    return -1;
}

static int rules_fit(int talk)
{
    for (const struct Rule *rule = 0; (rule = gen_rule(2, talk, rule)) != 0;) {
        int is_wrong = 0;

        switch (rule->kind) {
        case RULE_NEED: is_wrong = !is_carried(rule->value); break;
        case RULE_ABSENT: is_wrong = is_carried(rule->value); break;
        case RULE_AFTER: is_wrong = !is_seen(rule->value); break;
        case RULE_BEFORE: is_wrong = is_seen(rule->value); break;
        case RULE_FLAG: is_wrong = !STORY(rule->value); break;
        case RULE_NO_FLAG: is_wrong = STORY(rule->value); break;
        case RULE_GIVES: is_wrong = who_can_take() < 0; break;
        }
        if (is_wrong)
            return 0;
    }
    return 1;
}

static void pay(u32 meseta)
{
    enum { MOST = 9999999 };
    u32 all = ((u32)MESETA_HIGH << 16 | MESETA_LOW) + meseta;

    if (all > MOST)
        all = MOST;
    MESETA_HIGH = all >> 16;
    MESETA_LOW = all;
}

static void hand_over(int talk)
{
    for (const struct Rule *rule = 0; (rule = gen_rule(2, talk, rule)) != 0;) {
        if (rule->kind == RULE_PAYS)
            pay(rule->value);
        else if (rule->kind == RULE_GIVES && who_can_take() >= 0)
            p2_give(who_can_take(), rule->value);
    }
}

static int fits(const struct Talk2 *talk, int stage)
{
    int place = PLACE;

    if (!(talk->flags & (TALK_AUTO | TALK_EVENT)))        /* the dead do not talk, but no scene of the story is lost through them */
        for (int who = 0; who < PEOPLE; who++)
            if (talk->party >> who & 1 && !G16(PERSON(who) + P_HP))
                return 0;

    if (stage < talk->first || stage > talk->last || place < talk->place_first || place > talk->place_last ||
        (party_mask() & talk->party) != talk->party)
        return 0;
    if ((talk->flags & TALK_GONE) && ROUTE(ROUTE_STATE) != NEI_BEFORE)
        return 0;
    if ((talk->flags & TALK_FIRST) && nei_is_plus())
        return 0;
    return !(talk->flags & TALK_TWO) || PARTY_LAST >= 1;
}

/* kind: TALK_AUTO, TALK_HINT or 0 */
static int find(int kind)
{
    int stage = gen2_stage();

    for (int talk = 0; talk < TALKS_2; talk++)
        if ((gen2_talks[talk].flags & (TALK_AUTO | TALK_HINT | TALK_DISABLED | TALK_EVENT)) == kind &&
            (kind == TALK_HINT || !is_seen(talk)) && fits(&gen2_talks[talk], stage) && rules_fit(talk))
            return talk;
    return -1;
}

/* ---- a talk on the screen ---- */

enum { NOBODY = -1, SPEAKER_SECOND = 'x', SPEAKER_THIRD = 'y', SPEAKER_NONE = '-', FIRST_SPEAKER = '@' };

/* the number of the portrait, NOBODY for a page without a speaker, -2 if he is not here */
static int speaker_of(int letter)
{
    switch (letter) {
    case SPEAKER_NONE: return NOBODY;
    case SPEAKER_SECOND: return sc_companions[0];
    case SPEAKER_THIRD: return PARTY_LAST >= 2 ? sc_companions[1] : -2;
    }
    return letter - FIRST_SPEAKER;
}

/* Two faces fit on the screen.  Who speaks takes the side of the one who has been silent longer. */
static void play(int talk)
{
    char page[PAGE_ROOM];
    int faces[2] = { NOBODY, NOBODY }, last = 1, more = 1;

    sc_companions[0] = PARTY_LAST >= 1 ? PARTY(1) : HERO;
    sc_companions[1] = PARTY_LAST >= 2 ? PARTY(2) : HERO;
    sc_open();
    for (int number = 0; more; number++) {
        more = gen_page(gen2_talks[talk].text, number, page);
        int speaker = speaker_of(page[0]);
        if (speaker < NOBODY)
            continue;
        if (speaker != NOBODY) {
            int side = speaker == faces[0] ? 0 : speaker == faces[1] ? 1 : faces[0] == NOBODY ? 0 : !last;
            if (faces[side] != speaker) {
                sc_portrait(side, speaker);
                faces[side] = speaker;
            }
            last = side;
        }
        sc_say(page + 1);
    }
    sc_close();
    nei_waits();
    if (!(gen2_talks[talk].flags & (TALK_HINT | TALK_EVENT))) {
        NOTE(seen_byte(talk)) |= 1 << (talk & 7);
        hand_over(talk);
    }
}

/* ---- scenes that begin with a text of the game ----
 *
 * The remake tells the great moments of the story at length.  When the game is about to show its own text for one of them, the scene
 * comes first, and then only the last sentences of the game's text, so that its questions and everything behind it stay the same. */

#ifdef PORTABLE
#define GAME_LETTER(text, i) CARTRIDGE8((text) + (i))
#else
#define GAME_LETTER(text, i) R8((text) - (i))
#endif

/* Where sentence number "wanted" of a text begins; -1: how many sentences there are. */
static int find_sentence(u32 text, int wanted)
{
    enum { LINE = 0xC1, PAGE = 0xC3, END = 0xC4, QUESTION = 0xC5, STOP = 0x40, QUOTE = 0x42, ASKS = 0x43, CALLS = 0x44, LONGEST = 900 };
    int sentences = 0, after_stop = 1;

    for (int i = 0; i < LONGEST; i++) {
        int letter = GAME_LETTER(text, i);
        if (letter == END || letter == QUESTION)
            break;
        if (letter == STOP || letter == ASKS || letter == CALLS) {
            after_stop = 1;
        } else if (letter && letter != LINE && letter != PAGE && letter != QUOTE) {
            if (after_stop && sentences++ == wanted)
                return i;
            after_stop = 0;
        }
    }
    return wanted < 0 ? sentences : 0;
}

static u32 last_sentences(u32 text, int count)
{
    int all = find_sentence(text, -1), start = find_sentence(text, count < all ? all - count : 0);

#ifdef PORTABLE
    return text + start;
#else
    return text - start;
#endif
}

u32 gen2_event(int number, u32 address)
{
    int stage;
    u32 event = 1;                                        /* one bit for each; there are fewer than 32 (gen_script.py) */

    if (!script_is_new(2))
        return 0;
    stage = gen2_stage();
    for (int talk = 0; talk < TALKS_2; talk++) {
        int is_it = 0, tail = 1;

        if (!(gen2_talks[talk].flags & TALK_EVENT))
            continue;
        u32 bit = event;
        event <<= 1;
        if (gen2_talks[talk].flags & TALK_DISABLED || now.events_told & bit)
            continue;
        for (const struct Rule *rule = 0; (rule = gen_rule(2, talk, rule)) != 0;) {
            if (rule->kind == RULE_TEXT)
                is_it = rule->value == number;
            else if (rule->kind == RULE_TAIL)
                tail = rule->value;
        }
        if (is_it && fits(&gen2_talks[talk], stage) && rules_fit(talk)) {
            open_notes();
            now.events_told |= bit;
            play(talk);
            return last_sentences(address, tail);
        }
    }
    return 0;
}

/* What the player has missed, Nei's points, something new, her words in this place, and at last the next goal. */
void gen2_talk(void)
{
    open_notes();
    int talk = find(TALK_AUTO);

    if (talk >= 0) {
        play(talk);
        return;
    }
    if (nei_has_news()) {
        nei_talk();
        return;
    }
    talk = find(0);
    if (talk >= 0) {
        play(talk);
        return;
    }
    int is_nei_here = is_in_party(NEI), is_told = 0;
    if (ROUTE(ROUTE_STATE) == NEI_ALIVE) {
        now.nei_turn = !now.nei_turn;
        if (is_nei_here && now.nei_turn) {                /* a few words from her, and the goal the next time */
            nei_talk();
            return;
        }
    } else if (CLIMATROL_OVER ? ROUTE(ROUTE_STATE) != NEI_BEFORE : is_nei_here) {
        nei_talk();                                       /* how many points there are, and where the next one is */
        is_told = 1;
    }
    talk = find(TALK_HINT);
    if (talk >= 0)
        play(talk);
    else if (!is_told)
        ui_say("Nobody has anything new", "to say right now.");
}

static void come_home(int is_asked);                      /* those who stay at home, see below */

/* ---- once a frame ---- */

/* L was pressed, now or during the last step */
static int talk_is_wanted(void)
{
    enum { REMEMBERED_FRAMES = 40 };
    int is_held = !(dungeon_map_enabled(2) && dungeon_map_is_dungeon(2)) && (hw_keys() & K_L) != 0;

    if (is_held && !now.l_is_held)
        now.wait_for_talk = REMEMBERED_FRAMES;
    now.l_is_held = is_held;
    return now.wait_for_talk && now.wait_for_talk--;
}

void gen2_tick(void)
{
    if (now.mark != NOW_MARK) {
        now.mark = NOW_MARK;
        now.is_in_battle = now.party = now.was_home = now.l_is_held = now.wait_for_talk = 0;
        now.scene_place = NOBODY;
        now.events_told = now.nei_turn = now.asked_again = now.last_words = 0;
    }
    if (GAME_PART != PART_FIELD) {
        if (GAME_PART == PART_BATTLE)
            now.is_in_battle = 1;
        else if (GAME_PART != PART_BUILDING) {            /* the title: another game begins */
            now.is_in_battle = now.party = now.was_home = now.events_told = 0;
            now.scene_place = NOBODY;
        }
        return;
    }
    if (!script_is_new(2))
        return;
    open_notes();
    if (now.is_in_battle) {
        now.is_in_battle = 0;
        if (NOTE(NOTE_TASK) && NOTE(NOTE_BATTLES) < 250)
            NOTE(NOTE_BATTLES) += 1;
    }
    int is_wanted = talk_is_wanted();
    if (!ps2_idle())
        return;
    now.party = party_mask();
    if (now.was_home)                                     /* and nobody was exchanged there: gen2_home() */
        come_home(0);
    if (now.scene_place != PLACE)
        now.scene_place = NOBODY;
    if (now.scene_place == NOBODY) {
        int talk = find(TALK_AUTO);
        if (talk >= 0) {
            now.scene_place = PLACE;
            play(talk);
            return;
        }
    }
    if (is_wanted) {
        now.wait_for_talk = 0;
        ui_open(2);                                       /* some answers are only a message */
        gen2_talk();
        ui_close();
    }
}

/* ---- lines of the game that say more ---- */

const struct Line2 *gen2_line(int number)
{
    enum { HOME_AT_LAST = 0x908 };

    if (number == HOME_AT_LAST)
        now.was_home = 1;
    for (int i = 0; i < LINES_2; i++)
        if (gen2_lines[i].number == number)
            return script_is_new(2) && !(gen2_lines[i].flags & TALK_DISABLED) ? &gen2_lines[i] : 0;
    return 0;
}

/* ---- the people in the towns ---- */

static IN_SECTION(".people_2") int is_so(int what, int value)
{
    switch (what) {
    case IF_WITH: return (party_mask() & value) == value;
    case IF_HAS: return is_carried(value);
    case IF_HAS_NOT: return !is_carried(value);
    case IF_PLACE: return PLACE == value;
    case IF_FLAG: return STORY(value);
    case IF_GONE: return ROUTE(ROUTE_STATE) == NEI_BEFORE;
    }
    return 0;
}

IN_SECTION(".people_2") int gen2_words(int number, struct Words *words)
{
    enum { FIRST_OF_TOWNS = 0x1000 };                     /* before it: shops and the like, which have the same texts in every town */

    if (!script_is_new(2))
        return 0;
    now.asked_again = number == now.last_words ? now.asked_again + 1 : 0;
    now.last_words = number;
    return gen_words(2, number < FIRST_OF_TOWNS ? number | PLACE << 16 : number, now.asked_again, gen2_stage(), is_so, words);
}

/* ---- those who stay at home ----
 *
 * As in Generation:2 a pair makes what it knows about: Rudo and Kain weapons, Hugh and Kain armor, Anna and Hugh medicine, Amy and
 * Shir things for the way.  Generation:2 has new things for this; here they make things that this game has.  Everybody else who is
 * at home makes it go faster.  The numbers count battles. */

enum { AMY = 3, HUGH, ANNA, KAIN, SHIR, MOST_MADE = 5 };

static const struct {
    u8 pair;                                              /* one bit for each person; 0 = anybody */
    struct { u8 battles, thing; } made[MOST_MADE];
} workshops[] = {
    { 1 << RUDO | 1 << KAIN, { { 20, 0x6F }, { 40, 0x5E }, { 70, 0x75 }, { 110, 0x68 }, { 150, 0x78 } } },
    { 1 << HUGH | 1 << KAIN, { { 20, 0x49 }, { 40, 0x4B }, { 70, 0x30 }, { 100, 0x35 }, { 140, 0x3A } } },
    { 1 << ANNA | 1 << HUGH, { { 10, 0x11 }, { 20, 0x12 }, { 40, 0x13 }, { 80, 0x15 }, { 120, 0x16 } } },
    { 1 << AMY | 1 << SHIR, { { 15, 0x14 }, { 30, 0x0F }, { 45, 0x0E }, { 60, 0x10 }, { 75, 0x15 } } },
    { 0, { { 15, 0x11 }, { 40, 0x12 }, { 80, 0x13 }, { 255, 0 }, { 255, 0 } } },
};
enum { WORKSHOPS = sizeof workshops / sizeof *workshops, ANYBODY = WORKSHOPS - 1 };

static int count_bits(int mask)
{
    int count = 0;

    for (; mask; mask &= mask - 1)
        count++;
    return count;
}

/* who has joined, lives, and is not on the way */
static int people_at_home(void)
{
    int mask = 0;

    for (int who = RUDO; who < PEOPLE && who <= PEOPLE_JOINED; who++)
        if (!(now.party >> who & 1) && G16(PERSON(who) + P_HP))
            mask |= 1 << who;
    return mask;
}

static u32 experience_of(int who)
{
    return (u32)G16(PERSON(who) + P_EXPERIENCE) << 16 | G16(PERSON(who) + P_EXPERIENCE + 2);
}

/* the best thing that this many battles were enough for, 0 = none yet */
static int thing_made(int home)
{
    int possible[WORKSHOPS], count = 0;

    for (int i = 0; i < ANYBODY; i++)
        if ((home & workshops[i].pair) == workshops[i].pair)
            possible[count++] = i;
    int shop = count ? possible[RANDOM_LINE % count] : ANYBODY;
    int helpers = count_bits(home) - (count ? 2 : 1), thing = 0;
    int battles = NOTE(NOTE_BATTLES) * (3 + (helpers > 3 ? 3 : helpers)) / 3;

    for (int i = 0; i < MOST_MADE; i++)
        if (workshops[shop].made[i].thing && battles >= workshops[shop].made[i].battles)
            thing = workshops[shop].made[i].thing;
    return thing;
}

static void take_things(int home, int is_asked)
{
    char line[32];
    int thing = thing_made(home);

    if (!thing) {
        if (is_asked)
            ui_say("Nothing is finished yet.", 0);
        return;
    }
    if (BAGGAGE_COUNT >= BAGGAGE_PLACES) {
        ui_say("Something is finished, but", "the baggage room is full.");
        return;
    }
    BAGGAGE(BAGGAGE_COUNT) = thing;
    BAGGAGE_COUNT += 1;
    NOTE(NOTE_BATTLES) = 0;
    p2_item(thing, fmt_str(line, "Made at home: "));
    ui_say(line, "It is in the baggage room.");
}

/* Everybody gets half of what the hero has learned on the way. */
static void take_training(int home, int is_asked)
{
    u32 before = (u32)NOTE(NOTE_EXPERIENCE) << 16 | NOTE(NOTE_EXPERIENCE + 1) << 8 | NOTE(NOTE_EXPERIENCE + 2);
    u32 gain = experience_of(HERO) > before ? (experience_of(HERO) - before) / 2 : 0;
    char line[2][32];
    int lines = 0, any = 0;

    line[1][0] = 0;
    for (int who = RUDO; who < PEOPLE; who++) {
        if (!(home >> who & 1))
            continue;
        int level = p2_learn(who, gain);
        if (!level)
            continue;
        p2_member(who, line[lines]);
        char *end = line[lines];
        while (*end)
            end++;
        fmt_dec(fmt_str(end, " is at level "), level, 1);
        any = 1;
        if (++lines == 2) {
            ui_say(line[0], line[1]);
            lines = 0;
            line[1][0] = 0;
        }
    }
    if (lines)
        ui_say(line[0], 0);
    if (!any && is_asked)
        ui_say("They trained. No new level.", 0);
}

static void remember_experience(void)
{
    u32 experience = experience_of(HERO);

    NOTE(NOTE_EXPERIENCE) = experience >> 16;
    NOTE(NOTE_EXPERIENCE + 1) = experience >> 8;
    NOTE(NOTE_EXPERIENCE + 2) = experience;
}

/* What was done at home since the last visit.  is_asked: say something, too, if nothing was. */
static void come_home(int is_asked)
{
    int home = people_at_home(), task = NOTE(NOTE_TASK);

    now.was_home = 0;
    if (!home || (task != TASK_MAKE && task != TASK_TRAIN))
        return;
    if (!is_asked)
        ui_open(2);
    if (task == TASK_MAKE)
        take_things(home, is_asked);
    else
        take_training(home, is_asked);
    remember_experience();
    if (!is_asked)
        ui_close();
}

/* The party is put together: the game has forgotten the old one by now, now.party has not. */
void gen2_home(void)
{
    static const char *const tasks[] = { "MAKE THINGS", "TRAIN", "REST" };

    if (!script_is_new(2) || NOTE(NOTE_MARK) != MARK || PEOPLE_JOINED < AMY)
        return;
    ui_open(2);
    come_home(1);
    int before = NOTE(NOTE_TASK);
    ui_restore(0, 0, 30, 20);
    ui_help("What shall those do who", "stay at home?");
    int task = ui_list(7, 3, 16, tasks, 3, before ? before - TASK_MAKE : 0);
    if (task >= 0)
        NOTE(NOTE_TASK) = TASK_MAKE + task;
    if (NOTE(NOTE_TASK) != before)
        NOTE(NOTE_BATTLES) = 0;
    remember_experience();
    ui_close();
}
