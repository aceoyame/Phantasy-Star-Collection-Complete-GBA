/* ps2_options.c - Phantasy Star II: what the options do in the original program.  docs/OPTIONS.md lists them.
 *
 * See option_effects.h.  The table of the things is changed by ingame/ps2_things.c in both versions. */
#include "hooks.h"
#include "megadrive_games.h"
#include "option_effects.h"
#include "ps2.h"
#include "ps2_nei.h"

static int option(int which)
{
    return option_value(2, which);
}

/* ---- the cartridge ---- */

/* Changes of single bytes. */
static const struct {
    u8 option, count;
    u32 place;
    u8 bytes[5];
} byte_changes[] = {
    /* the last page of a text that somebody has forgotten to end */
    { OPT_CUT_CONTENT, 1, 0x1B7AB, { 0xC4 } },
    /* a man in Arima has something else to say after Climatrol: text 1696h, not 1694h */
    { OPT_CUT_CONTENT, 1, 0xE6BB, { 0x96 } },
    /* group A6h: a VAN LEADR of each kind, not two of the first */
    { OPT_CUT_CONTENT, 5, 0x2372A + 5 * 0xA5, { 0x58, 1, 0x59, 1, 7 } },
    /* technique 35h has no name in the original */
    { OPT_CUT_CONTENT, 5, 0x13710, { 0x1C, 0x23, 0x1F, 0x10, 0x0F } },              /* RYUFE */
};

/* Changes of texts, which keep their length.  '\n' is the end of a line, '\f' that of a page. */
static const struct {
    u8 option;
    u32 place;
    const char *text;
} text_changes[] = {
    { OPT_CUT_CONTENT, 0x1B119, "cute. " },   /* the teacher of the pupil: smart. */
    /* Tyler: you that I happened to be close by.  Your friends are also being revived right now; they (should awake any moment) */
    { OPT_CUT_CONTENT, 0x22D28, "you that I was nearby.\nYou were all dead.\nI recovered your bodies.\nYour friends' clones" },

    /* The people introduce themselves.  The other names are not in the texts: ps2_names.c */
    /* you.  My name is Rudo, which is short for Rudolf Steiner.  Maybe */
    { OPT2_NAMES, 0x1A753, "you. Let me introduce\nmyself. My name is\fRudger Steiner. Maybe" },
    { OPT2_NAMES, 0x1A7D4, "Anne Saga. I hear that" },                    /* Amy Sage.  I heard that */
    { OPT2_NAMES, 0x1A8D0, "ey Reane, a   " },                            /* (Hu)gh Thompson, a */
    { OPT2_NAMES, 0x1AA08, "mia\nAmirski. I'" },                          /* (A)nna Zirski.  I a(m known as) */
    { OPT2_NAMES, 0x1AC32, " name is\nKinds Ji An. " },                   /* (My birth)in' name be Josh Kain. */
    /* just as handsome as they say.  I am Shir Gold.  I am a thief.  I care */
    { OPT2_NAMES, 0x1AC89, "as handsome as they\nsay. I'm Shilka Levinia.\nI'm a thief. I care  " },
    { OPT2_NAMES, 0x1AD79, "lka of the wind!\nNone can catch me! Do " },   /* (Shi)r of the wind!  Nothing can catch me!  Do */
    { OPT2_NAMES, 0x1A61C, "lka of the wind,\nsinc" },                    /* (Shi)r of the wind, becaus(e) */
    { OPT2_NAMES, 0x1ADEC, "lka's on\nher way" },                         /* (Shi)r is coming back */
    { OPT2_NAMES, 0x210B9, "Shilka is missing?!" },                       /* What?  Shir is gone? */
};

static void change_cartridge(const u8 *options)
{
    for (unsigned i = 0; i < sizeof byte_changes / sizeof *byte_changes; i++)
        for (int k = 0; k < byte_changes[i].count; k++)
            cartridge_byte(byte_changes[i].place + k, options[byte_changes[i].option], byte_changes[i].bytes[k]);
    for (unsigned i = 0; i < sizeof text_changes / sizeof *text_changes; i++)
        for (int k = 0; text_changes[i].text[k]; k++) {
            int letter = text_changes[i].text[k];
            cartridge_byte(text_changes[i].place + k, options[text_changes[i].option],
                           letter == '\n' ? 0xC1 : letter == '\f' ? 0xC3 : letter_code(letter));
        }
}

/* ---- techniques of Hugh ----
 *
 * He learns only RES for the field, although his list goes on with GIRES: the number of his techniques does not grow (BUG FIXES).  A third
 * one, RYUFE, was left out (CUT CONTENT).  Like the GBA version this counts them anew, so it does not matter when an option changes. */

enum { HUGH = 4, HUGHS_TECHNIQUES = 0x1158E, GIRES = 0x28, RYUFE = 0x35, LEVEL_FOR_MORE = 30 };

static void count_techniques_of_hugh(const u8 *options)
{
    volatile u8 *count = &G8(PERSON(HUGH) + P_TECHNIQUES + 1);
    int fixes = options[OPT_BUG_FIXES], cut = options[OPT_CUT_CONTENT];

    CARTRIDGE8(HUGHS_TECHNIQUES + 1) = cut && !fixes ? RYUFE : GIRES;
    CARTRIDGE8(HUGHS_TECHNIQUES + 2) = cut && !fixes ? GIRES : cut ? RYUFE : 0;
    if ((*count & 31) >= 1 && (*count & 31) <= 3)
        *count = 1 + (G16(PERSON(HUGH) + P_LEVEL) >= LEVEL_FOR_MORE ? fixes + cut : 0);
}

/* RYUFE gives 28 TP to somebody else.  A624h: the menu jumps to the effect of a technique, D0 = 4 x (technique - RES), D1 = step. */
static void effect_of_technique(void)
{
    enum { RES = 0x27, GIVEN = 28, CLOSE_WINDOWS = 0x110C6, CANNOT_USE = 0xA65C, RETURN = 0xA66E };
    enum { TEXT_IS_DEAD = 0x102, TEXT_NOT_ENOUGH = 0x103, TEXT_DONE = 0x109, MESSAGE_WINDOW = 8 };
    u32 from = PERSON(G16(0xDE60) & 7), to = PERSON(G16(0xDE62) & 7);

    if (D0W != 4 * (RYUFE - RES) || !option(OPT_CUT_CONTENT))
        return;
    if (D1W != 1) {
        go_on_at(D1W ? CLOSE_WINDOWS : RETURN);
        return;
    }
    G16(0xDE10) = MESSAGE_WINDOW;
    G16(0xDE5A) = 2;
    if (!G16(to + P_HP)) {
        G16(0xCD00) = TEXT_IS_DEAD;
    } else if (G16(from + P_TP) < GIVEN) {
        G16(0xCD00) = TEXT_NOT_ENOUGH;
    } else {
        if (from != to) {
            int tp = G16(to + P_TP) + GIVEN;
            G16(from + P_TP) -= GIVEN;
            G16(to + P_TP) = tp > G16(to + P_MAX_TP) ? G16(to + P_MAX_TP) : tp;
        }
        G16(0xCD00) = TEXT_DONE;
    }
    go_on_at(RETURN);
}

/* ---- battles ---- */

/* ENEMIES: the record of an enemy is complete, A6 = its place.  HP and the other values in quarters. */
static void enemy_is_ready(void)
{
    static const u8 quarters[4][2] = { { 4, 4 }, { 2, 3 }, { 6, 5 }, { 8, 6 } };       /* NORMAL, EASY, HARD, EXPERT */
    static const struct {
        u8 field, is_other;
    } values[] = { { 0x02, 0 }, { 0x04, 0 }, { 0x1C, 1 }, { 0x1E, 1 } };               /* HP, most HP, attack, defense */
    int strength = option(OPT_ENEMIES);

    for (int i = 0; i < 4; i++) {
        volatile u16 *value = &G16(A6 + values[i].field);
        int stronger = *value * quarters[strength][values[i].is_other] / 4;
        *value = stronger > 0x7FFF ? 0x7FFF : stronger;
    }
}

/* D0 = what everybody gets, or what the purse gets */
static void experience(void)
{
    D0 *= option(OPT_EXPERIENCE) + 1;
}

static void meseta(void)
{
    D0 *= option(OPT_MESETA) + 1;
}

/* BUG FIXES: 256 x dexterity / agility is the chance to hit.  From dexterity 256 on, the original forgets the highest bits.  D0 =
 * dexterity, A1 = the enemy; the division comes next and needs a result below 65,536. */
static void chance_to_hit(void)
{
    u32 agility = G16(A1 + 0x14), product = D0W << 8;

    if (!option(OPT_BUG_FIXES))
        return;
    D0 = agility && product > (agility << 16) - 1 ? (agility << 16) - 1 : product;
    go_on_at(0x276A);
}

/* BUG FIXES: nobody runs away from an enemy with a chance of 0, not even with the random number 0 in D0. */
static void escape(void)
{
    enum { ESCAPE_CHANCE = 0xCB18, FAILED = 0xF480 };

    if (!G16(ESCAPE_CHANCE) && !D0W && option(OPT_BUG_FIXES))
        go_on_at(FAILED);
}

/* BUG FIXES: SHINB frightens the enemies.  The original calls the wrong routine to find out if it works, and it always does. */
static void shinb(void)
{
    if (option(OPT_BUG_FIXES))
        call_routine(0x27C8, 0x22D6);
}

/* ---- CUT CONTENT: scenes ---- */

/* The first visit to the roof of the Central Tower begins with another text, every second time. */
static void central_tower(void)
{
    enum { SCENE_TEXT = 0xD05, RETURN = 0xC0AA };

    hook_memory.tower_text_was_shown = option(OPT_CUT_CONTENT) && !hook_memory.tower_text_was_shown;
    if (hook_memory.tower_text_was_shown) {
        G16(0xCD00) = SCENE_TEXT;
        go_on_at(RETURN);                     /* the next step stays the same, so the usual text follows */
    }
}

/* The inventor of the gum knows somebody who has some already. */
static void inventor_of_gum(void)
{
    enum { GUM = 4, HAS_ENOUGH = 0xB08, RETURN = 0xC8E0 };

    if (!option(OPT_CUT_CONTENT))
        return;
    for (int place = 0; place <= PARTY_LAST && place < BIGGEST_PARTY; place++)
        for (int i = 0; i < THING_PLACES; i++)
            if ((G8(PERSON(PARTY(place)) + P_THINGS + i) & ITEM_MASK) == GUM) {
                G16(0xCD00) = HAS_ENOUGH;
                G16(0xDE5A)++;
                go_on_at(RETURN);
                return;
            }
}

/* BUG FIXES: this text stops in the middle of a sentence.  Returns the address of the whole one, or 0. */
u32 ps2_repaired_text(u32 address)
{
    enum { HIGH_MOUNTAIN = 0x20FF2, ROOM = 0x200 };                                    /* place in OWN_TEXT2 */
    static const char text[] = "There is a high rocky\nmountain in front of\f\1 and the others!\nIs this Uzo mountain?";

    if (address != HIGH_MOUNTAIN || !option(OPT_BUG_FIXES))
        return 0;
    for (int i = 0; i < (int)sizeof text; i++)
        OWN_TEXT2(ROOM + i) = text[i] == '\n' ? 0xC1 : text[i] == '\f' ? 0xC3 : text[i] == 1 ? 0xBB : text[i] ? letter_code(text[i]) : 0xC4;
    return OWN_TEXT2_ADDRESS + ROOM;
}

/* ---- */

void ps2_options_tick(void)
{
    u8 record[OPTION_RECORD_MAX] = { 0 };

    opt_load(2, record);
    if (GAME_PART == PART_FIELD)
        count_techniques_of_hugh(record);
    if (options_are_new(record)) {
        change_cartridge(record);
        correct_checksum();
    }
    ps2_names_tick();
}

const struct Hook ps2_option_hooks[] = {
    { PS2_ENEMY, enemy_is_ready },
    { PS2_EXPERIENCE, experience },
    { PS2_MESETA, meseta },
    { PS2_HIT, chance_to_hit },
    { PS2_ESCAPE, escape },
    { PS2_SHINB, shinb },
    { PS2_TECHNIQUE, effect_of_technique },
    { PS2_TOWER, central_tower },
    { PS2_GUM, inventor_of_gum },
    { 0, 0 },
};
