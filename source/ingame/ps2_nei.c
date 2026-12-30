/* ps2_nei.c - Phantasy Star II: the way to save Nei, step by step.  Overview in ps2_nei.h. */
#include "ui.h"
#include "scene.h"
#include "ps2.h"
#include "ps2_nei.h"
#include "nei_text.h"
#ifdef GENERATIONS
#include "generations.h"
#endif

/* It stands beside the long lists, there is no room for it with the other menus (link.ld). */
#ifdef PORTABLE
#define BESIDE_LISTS
#else
#define BESIDE_LISTS __attribute__((section(".nei"), noinline))
#endif

enum { SOUND_GIFT = 0xA2, HAS_NECKLACE = 1, HAS_CLAW = 2, MAGIC_CAP = 0x29 };

/* The way is open in every game, from the first one on, and with every script. */
int nei_route(void)
{
    return 1;
}

int nei_is_plus(void)
{
    return ROUTE(ROUTE_MARK) == 'N';
}

int is_in_party(int who)
{
    for (int place = 0; place <= PARTY_LAST && place < BIGGEST_PARTY; place++)
        if (PARTY(place) == who)
            return 1;
    return 0;
}

/* ---- the talks ---- */

static int is_held(int talk)
{
    return ROUTE(ROUTE_TALKS + (talk >> 3)) >> (talk & 7) & 1;
}

int nei_talks(void)
{
    int held = 0;

    for (int talk = 0; talk < TALKS; talk++)
        held += is_held(talk);
    return held;
}

int nei_points(void)
{
    return nei_talks() + !!(ROUTE(ROUTE_FLAGS) & FLAG_CLIMATROL_POINT);
}

/* Only the nineteen distinct pre-event conversations can qualify the route. */
int can_intervene(void)
{
    return nei_route() && ROUTE(ROUTE_STATE) == NEI_BEFORE &&
           !CLIMATROL_OVER && !(ROUTE(ROUTE_FLAGS) & FLAG_CLIMATROL_POINT) &&
           is_in_party(NEI) && nei_talks() == TALKS;
}

/* The first 13 talks belong to places (first and last map number), the others to companions from Rudo to Shir. */
static const struct {
    u8 first, last;
} talk_places[TALKS_IN_PLACES] = {
    { 0x04, 0x04 },                                       /* Paseo */
    { 0x00, 0x00 },                                       /* Mota, the open land */
    { 0x05, 0x05 },                                       /* Arima */
    { 0x17, 0x1A },                                       /* Shure */
    { 0x06, 0x06 },                                       /* Oputa */
    { 0x1B, 0x1D },                                       /* Nido Tower */
    { 0x07, 0x07 },                                       /* Zema */
    { 0x08, 0x08 },                                       /* Kueri */
    { 0x09, 0x09 },                                       /* Piata */
    { 0x32, 0x35 },                                       /* Bio Lab */
    { 0x1E, 0x23 },                                       /* Roron */
#ifdef GENERATIONS
    { 0x12, 0x13 },                                       /* Uzo Island, and the passage under the sea behind it */
#else
    { 0x13, 0x13 },                                       /* Uzo Island */
#endif
    { 0x36, 0x3D },                                       /* Climatrol */
};

static int companion_of(int talk)
{
    return talk - TALKS_IN_PLACES + RUDO;
}

/* The talk that is possible here and now, -1 = nothing new.  Her place comes first: one arrival is always enough for it. */
static int find_talk(void)
{
    for (int talk = 0; talk < TALKS_IN_PLACES; talk++)
        if (PLACE >= talk_places[talk].first && PLACE <= talk_places[talk].last && !is_held(talk))
            return talk;
    for (int talk = TALKS_IN_PLACES; talk < TALKS; talk++)
        if (is_in_party(companion_of(talk)) && G16(PERSON(companion_of(talk)) + P_HP) && !is_held(talk))
            return talk;
    return -1;
}

/* The names in the list are written in capitals. */
static BESIDE_LISTS char *write_name(char *out, const char *name)
{
    for (int in_word = 0; *name; name++) {
        *out++ = in_word ? *name | 0x20 : *name;          /* a blank stays one */
        in_word = *name != ' ';
    }
    *out = 0;
    return out;
}

/* How many talks have been held, and what she still wishes for.  Somebody who has not travelled with her yet comes first: this is said
 * at home, where the party is put together. */
static BESIDE_LISTS void tell_wish(char *count, char *wish)
{
    int talk = TALKS_IN_PLACES;

    fmt_str(fmt_dec(count, nei_talks(), 1), " of 19 talks.");
    while (talk < TALKS && (is_held(talk) || companion_of(talk) > PEOPLE_JOINED))
        talk++;
    if (talk < TALKS) {
        fmt_str(write_name(fmt_str(wish, "Can "), talks[talk].name), " come along?");
        return;
    }
    for (talk = 0; talk < TALKS_IN_PLACES && is_held(talk); talk++)
        ;
    if (talk < TALKS_IN_PLACES)
        fmt_str(write_name(fmt_str(wish, "Show me "), talks[talk].name), "!");
    else
        fmt_str(wish, nei_talks() == TALKS ? "Say No to Neifirst." : "Somebody is missing.");
}

static BESIDE_LISTS void say_wish(void)
{
    char count[32], wish[32];

    fmt_str(wish, "Nei: ");
    tell_wish(count, wish + 5);
    ui_say(wish, count);
}

static BESIDE_LISTS void hold_talk(int talk)
{
    char status[64], wish[32];

    ROUTE(ROUTE_TALKS + (talk >> 3)) |= 1 << (talk & 7);
    tell_wish(status, wish);
    char *end = status;
    while (*end)
        end++;
    *end = '\n';
    fmt_str(end + 1, wish);
    scene_bond(talks[talk].text, talk < TALKS_IN_PLACES ? HERO : companion_of(talk), status);
}

/* This is a story token, not a new item ID. Old saves retain the same bits. */
static void give_necklace(void)
{
    scene_talk(TEXT_GIFT, RUDO);
    sc_song(SOUND_GIFT);
    ROUTE(ROUTE_SWAP) |= HAS_NECKLACE;
    scene_talk(TEXT_GIFT2, RUDO);
}

/* The cat in Skure: 0 = nothing (more) to swap, or what stands in the way. */
enum Trade { NO_TRADE, NOTHING_SHINY, NO_RUDO, NO_CAP, FULL_HANDS, TRADE };

static BESIDE_LISTS int trade_here(void)
{
    int swap = ROUTE(ROUTE_SWAP);

    if (ROUTE(ROUTE_STATE) != NEI_ALIVE || (PLACE != PLACE_SKURE_B1 && PLACE != PLACE_SKURE_B2) || (swap & HAS_CLAW))
        return NO_TRADE;
    if (!(swap & HAS_NECKLACE))
        return NOTHING_SHINY;
    if (!is_in_party(RUDO))
        return NO_RUDO;
    if ((G8(PERSON(HERO) + P_WORN) & ITEM_MASK) != MAGIC_CAP)
        return NO_CAP;
    return G8(PERSON(NEI) + P_THING_COUNT) < THING_PLACES ? TRADE : FULL_HANDS;
}

static BESIDE_LISTS void talk_with_cat(int trade)
{
    static const char *const words[] = { 0, TEXT_TRADE_HINT, TEXT_TRADE_RUDO, TEXT_TRADE_CAP, TEXT_FULL, TEXT_TRADE };

    if (trade == TRADE) {
        p2_give(NEI, THING_ANIMAL_CLAW);
        ROUTE(ROUTE_SWAP) |= HAS_CLAW;
    }
    scene_talk(words[trade], HERO);
    if (trade == TRADE)
        sc_song(SOUND_GIFT);
}

/* The optional gift never replaces a talk or becomes a condition for her way. */
static int gift_waits(void)
{
    return !(ROUTE(ROUTE_SWAP) & (HAS_NECKLACE | HAS_CLAW)) && PLACE == PLACE_OPUTA && is_in_party(RUDO);
}

static int can_talk(void)
{
    return is_in_party(NEI) && G16(PERSON(NEI) + P_HP);
}

static void chat(int number)
{
    static const char *const small_talk[] = { TEXT_SMALL1, TEXT_SMALL2, TEXT_SMALL3 };

    scene_talk(small_talk[number % SMALL_TALKS], HERO);
}

/* ---- she speaks up by herself ----
 *
 * Whoever takes her along hears her talks: one for each arrival at a place, when the party has walked a little.  The gift, the swap
 * and the call from the Clone Labs come in the same way.  Nothing here needs a button. */

enum { VISIT = 0x4E56, ARRIVED = 90, LATER = 360 };       /* frames on the map */
static struct Visit {
    u16 mark, place, wait;
    u8 has_spoken, trade;                                 /* during this visit; what the cat has said already */
} visit;

/* Another scene has just been shown. */
void nei_waits(void)
{
    visit.wait = LATER;
}

/* Returns whether there was something. */
static BESIDE_LISTS int speak_up(void)
{
    int state = ROUTE(ROUTE_STATE), trade = trade_here(), talk;

    if (state == NEI_WAKING && !(ROUTE(ROUTE_FLAGS) & FLAG_CALLED)) {
        ROUTE(ROUTE_FLAGS) |= FLAG_CALLED;
        ui_open(2);
        ui_say("A call from the Clone Labs:", "Nei has opened her eyes!");
        ui_close();
        return 1;
    }
    if (!can_talk() || !(state == NEI_BEFORE ? !CLIMATROL_OVER : state == NEI_ALIVE))
        return 0;
    if (trade != visit.trade) {
        visit.trade = trade;
        if (trade)
            talk_with_cat(trade);
        return 1;
    }
    if (visit.has_spoken)
        return 0;
    if (state == NEI_BEFORE && (talk = find_talk()) >= 0)
        hold_talk(talk);
    else if (gift_waits())
        give_necklace();
    else if (state == NEI_ALIVE && ROUTE(ROUTE_CHATS) < SMALL_TALKS && !trade)
        chat(ROUTE(ROUTE_CHATS)++);
    else
        return 0;
    visit.has_spoken = 1;
    return 1;
}

static BESIDE_LISTS void nei_tick(void)
{
    if (visit.mark != VISIT || visit.place != PLACE) {
        visit.mark = VISIT;
        visit.place = PLACE;
        visit.wait = ARRIVED;
        visit.has_spoken = visit.trade = 0;
    }
    if (visit.wait)
        visit.wait--;
    else if (ps2_idle() && speak_up())
        visit.wait = LATER;
}

#ifdef GENERATIONS
/* TALK or L with Script: Generations: the same without waiting, or how things are. */
BESIDE_LISTS int nei_has_news(void)
{
    int state = ROUTE(ROUTE_STATE);

    if (state == NEI_WAKING)
        return 1;
    if (!can_talk() || (state == NEI_BEFORE ? CLIMATROL_OVER : state != NEI_ALIVE))
        return 0;
    return (state == NEI_BEFORE && find_talk() >= 0) || gift_waits() || trade_here();
}
#endif

/* Her part of TALK, and of the tool that goes to the gift and the swap. */
BESIDE_LISTS void nei_talk(void)
{
    int state = ROUTE(ROUTE_STATE);

    visit.wait = LATER;
    if (state == NEI_WAKING) {
        ui_say("Visit Paseo Clone Labs.", 0);
    } else if (state == NEI_LAB || (state == NEI_BEFORE && CLIMATROL_OVER)) {
        ui_say(state == NEI_LAB ? "Nei is in the Clone Labs." : "Nei is gone.", 0);
    } else if (!can_talk()) {
        ui_say(is_in_party(NEI) ? "Nei cannot talk now." : "Nei is waiting at home.", 0);
    } else if (state == NEI_BEFORE && find_talk() >= 0) {
        hold_talk(find_talk());
    } else if (gift_waits()) {
        give_necklace();
    } else if (trade_here()) {
        visit.trade = trade_here();
        talk_with_cat(visit.trade);
    } else if (state == NEI_BEFORE) {
        say_wish();
    } else {
        chat(remembered.small_talk++);
    }
}

/* ---- the game's own texts, where the story takes the other way ---- */

#define TEXT_NUMBER R16(0x0203D3E8)                       /* the text that starts, noted by hooks_ps2_ps3.s */
#define NEXT_STEP   R16(0x0203D3EA)                       /* FIGHT_TOGETHER: after this text the party steps in */
enum { FIGHT_TOGETHER = 'T' };

/* numbers of texts of the game */
enum { GAME_TEXT_NEI_REFUSES = 0x1822, GAME_TEXT_NEI_DIES = 0x1827, GAME_TEXT_LAB_CLONE = 0x401, GAME_TEXT_LAB_HELLO = 0x408 };

/* the game's codes inside a text */
enum { CODE_HERO = 0xBB, CODE_LINE = 0xC1, CODE_PAGE = 0xC3, CODE_END = 0xC4, CODE_QUESTION = 0xC5 };

static const char text_refuses[] = "Nei stood with her head\ndown. Then somebody\nstepped up beside her.";
static const char text_falls[] = "\020 calls Nei's name.\nOnce. Twice. He does\nnot stop.\f"
                                 "Then, very faintly, her\nhand closes around his.";
static const char text_lab_keeps_her[] = "Welcome to the Clone\nLabs! Oh~ this girl.\nNei?\f"
                                         "Her cells are ruined.\nNobody can use them for\nanything~ no, wait.\f"
                                         "They hold on to each\nother! I have never\nseen that before.\f"
                                         "Leave her with me. I\npromise nothing. Come\nback when you have been\f"
                                         "on the road for a while.";
static const char text_after_waking[] = "Take good care of her.\nIs there anyone else you\nwould like returned?";

/* Writes a text in the game's own codes.  Returns where the game finds it. */
static u32 in_game_codes(const char *text, int end_code)
{
    int place = 0;

    for (; *text; text++) {
        switch (*text) {
        case '\n': OWN_TEXT2(place++) = CODE_LINE; break;
        case '\f': OWN_TEXT2(place++) = CODE_PAGE; break;
        case '\020': OWN_TEXT2(place++) = CODE_HERO; break;
        default: OWN_TEXT2(place++) = letter_code(*text); break;
        }
    }
    OWN_TEXT2(place) = end_code;
    return OWN_TEXT2_ADDRESS;
}

#ifdef GENERATIONS
static int put_page(int place, const char *letter, int end_code)
{
    for (; *letter; letter++)
        OWN_TEXT2(place++) = *letter == '\n' ? CODE_LINE : *letter == '\020' ? CODE_HERO : letter_code(*letter);
    OWN_TEXT2(place++) = end_code;
    return place;
}

/* A line of Script: Generations, page by page. */
static u32 long_line(const struct Line2 *line)
{
    char page[PAGE_ROOM];
    int place = 0, more = 1;

    for (int number = 0; more; number++) {
        more = gen_page(line->text, number, page);
        place = put_page(place, page, more ? CODE_PAGE : line->flags & LINE_QUESTION ? CODE_QUESTION : CODE_END);
    }
    return OWN_TEXT2_ADDRESS;
}

/* What somebody in a town says. */
static u32 other_words(const struct Words *words)
{
    char *page = PEOPLE_ROOM(2)->page;
    int place = 0;

    for (int number = 0; number < words->pages; number++) {
        gen_words_page(words, number, page);
        place = put_page(place, page, number + 1 < words->pages ? CODE_PAGE : words->is_question ? CODE_QUESTION : CODE_END);
    }
    return OWN_TEXT2_ADDRESS;
}
#endif

int nei_lab_ready(int place)
{
    return ROUTE(ROUTE_STATE) == NEI_WAKING && place == PLACE_PASEO;
}

int nei_wake_at(int place)
{
    if (!nei_lab_ready(place))
        return 0;
    scene_waking();
    nei_revive();
    return 1;
}

/* hooks_ps2_ps3.s asks here for every text; address: the game's own.  Returns the address of another text, or 0 to keep it. */
u32 ps2_text(u32 address)
{
    int state = ROUTE(ROUTE_STATE);

    switch (TEXT_NUMBER) {
    case GAME_TEXT_NEI_REFUSES:
        if (can_intervene()) {
            NEXT_STEP = FIGHT_TOGETHER;
            return in_game_codes(text_refuses, CODE_END);
        }
        break;
    case GAME_TEXT_NEI_DIES:
        if (state == NEI_TOGETHER) {
            G16(PERSON(NEI) + P_HP) = 0;
            G16(PERSON(NEI) + P_TP) = 0;
            ROUTE(ROUTE_STATE) = NEI_LAB;
            ROUTE(ROUTE_FLAGS) &= ~FLAG_CALLED;
            return in_game_codes(text_falls, CODE_END);
        }
        break;
    case GAME_TEXT_LAB_HELLO:
        if (state == NEI_LAB)
            return in_game_codes(text_lab_keeps_her, CODE_END);
        break;
    case GAME_TEXT_LAB_CLONE:
        if (nei_wake_at(PLACE)) {
            return in_game_codes(text_after_waking, CODE_QUESTION);
        }
        break;
    }
#ifdef GENERATIONS
    const struct Line2 *line = gen2_line(TEXT_NUMBER);
    if (line)
        return long_line(line);
    struct Words words;
    if (gen2_words(TEXT_NUMBER, &words))
        return other_words(&words);
    return gen2_event(TEXT_NUMBER, address);
#else
    (void)address;
    return 0;
#endif
}

/* ---- she comes back ---- */

/* She walks behind the hero if there is room; otherwise she waits at home. */
static void join_party(void)
{
    int last = PARTY_LAST;

    if (is_in_party(NEI) || last >= BIGGEST_PARTY - 1)
        return;
    for (int place = last; place > 0; place--)
        PARTY(place + 1) = PARTY(place);
    PARTY(1) = NEI;
    PARTY_LAST = last + 1;
}

void nei_revive(void)
{
    u32 nei = PERSON(NEI);
    int already_migrated = has_new_things();

    G16(nei + P_STATUS) = 0;
    G16(nei + P_HP) = G16(nei + P_MAX_HP);
    G16(nei + P_TP) = G16(nei + P_MAX_TP);
    ROUTE(ROUTE_STATE) = NEI_ALIVE;
    ROUTE(ROUTE_FLAGS) |= FLAG_NEW_THINGS;
    /* The item IDs are already in their new meaning on later NG+ cycles. */
    if (!already_migrated)
        replace_old_things();
    write_tables();
    join_party();
}

/* The party is put together at home (hooks_ps2_ps3.s): does Nei set out with the hero?  The game asks for "Climatrol is over"; 0
 * means that she does, as before Climatrol. */
int ps2_home(void)
{
#ifdef GENERATIONS
    gen2_home();
#endif
    if (!CLIMATROL_OVER) {                                /* she comes along, and says what she still wishes for */
        if (ROUTE(ROUTE_STATE) == NEI_BEFORE && nei_talks() < TALKS) {
            ui_open(2);
            say_wish();
            ui_close();
        }
        return 0;
    }
    if (ROUTE(ROUTE_STATE) != NEI_ALIVE || !G16(PERSON(NEI) + P_HP))
        return CLIMATROL_OVER;
    ui_open(2);
    int answer = ui_ask("Shall Nei come along?", 0);
    ui_close();
    return answer ? 0 : CLIMATROL_OVER;
}

/* ---- once a frame ---- */

#ifdef GENERATIONS
static void old_tick(void);

void ps2_tick(void)
{
    old_tick();
    gen2_tick();
}

static void old_tick(void)
#else
void ps2_tick(void)
#endif
{
    if (tables_are_old()) {
        write_tables();
        if (GAME_PART == PART_FIELD)
            p2_repair_values();
    }
    if (GAME_PART != PART_FIELD)
        return;

    if (NEXT_STEP == FIGHT_TOGETHER && ps2_idle()) {
        NEXT_STEP = 0;
        if (!can_intervene())
            return;
        scene_together();
        ROUTE(ROUTE_STATE) = NEI_TOGETHER;
        if (!G16(PERSON(NEI) + P_HP))
            G16(PERSON(NEI) + P_HP) = 1;
        FIGHT_NUMBER = P2_STORY_FIGHT;                    /* Neifirst against the whole party */
        EVENT = 0x200;                                    /* the event the game starts after this fight */
        GAME_PART = PART_BATTLE;
        return;
    }

    /* The event-completion point is intentionally separate from the nineteen.
     * Old saves after Climatrol gain it on the first settled field frame. */
    if (nei_route() && CLIMATROL_OVER && !BUILDING_CHAIN &&
        !(ROUTE(ROUTE_FLAGS) & FLAG_CLIMATROL_POINT) && ps2_idle())
        ROUTE(ROUTE_FLAGS) |= FLAG_CLIMATROL_POINT;

    /* She needs time: she wakes up once the events after Climatrol are over and the hero is on his way again. */
    if (ROUTE(ROUTE_STATE) == NEI_LAB && CLIMATROL_OVER && !BUILDING_CHAIN && PLACE != PLACE_PASEO && ps2_idle())
        ROUTE(ROUTE_STATE) = NEI_WAKING;

    ps2_offer_plus();
    nei_tick();
}

/* ---- the ending: her page after those of the others (hooks_ps2_ps3.s) ---- */

void ps2_page(void)
{
    static const char *const lines[] = { "They made me", "to be an end.", "I chose to be", "a beginning!" };

    if (ROUTE(ROUTE_STATE) == NEI_ALIVE && sc_art(ART_EARTHMEN))
        sc_page(ART_EARTHMEN, lines, 4);
}
