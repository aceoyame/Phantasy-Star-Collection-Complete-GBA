/* ps2_nei_tools.c - Phantasy Star II, debug menu, NEI ROUTE: every step of Nei's story without playing up to it. */
#include "ui.h"
#include "scene.h"
#include "ps2.h"
#include "ps2_nei.h"
#include "nei_text.h"

enum Tool {
    TOOL_OPEN_WAY,
    TOOL_ALL_TALKS,
    TOOL_CLIMATROL,
    TOOL_IN_LABS,
    TOOL_WAKE_NOW,
    TOOL_NEW_THINGS,
    TOOL_SCENES,
    TOOL_START_ANEW,
    TOOL_EXCHANGE, TOOL_NEG_CASES, TOOL_SNAPSHOT,
    TOOLS
};

static const struct UiRow tools[TOOLS] = {
    [TOOL_EXCHANGE] = { "GIFT OR EXCHANGE", UI_HELP("She speaks on arrival."), UI_HELP("Oputa gift, Skure trade.") },
    [TOOL_NEG_CASES] = { "CHECK REJECTIONS", UI_HELP("Tests missing points and"), UI_HELP("late points. No changes.") },
    [TOOL_SNAPSHOT] = { "SNAPSHOT / RESTORE", UI_HELP("Press once to save here."), UI_HELP("Again or B to restore.") },
    [TOOL_OPEN_WAY] = { "WAY OPEN IN THIS GAME", UI_HELP("It is open in every game."), UI_HELP("Kept for older saves.") },
    [TOOL_ALL_TALKS] = { "ALL TALKS HELD", UI_HELP("All 19 qualifying points"), UI_HELP("before Climatrol.") },
    [TOOL_CLIMATROL] = { "GO TO CLIMATROL", UI_HELP("Goes to the top floor, just"), UI_HELP("before Neifirst.") },
    [TOOL_IN_LABS] = { "NEI IS IN THE LABS", UI_HELP("Needs 19 talks and Nei."), UI_HELP("Adds point 20. HP/TP zero.") },
    [TOOL_WAKE_NOW] = { "NEI WAKES NOW", UI_HELP("Run the Paseo lab scene"), UI_HELP("after lab preparation.") },
    [TOOL_NEW_THINGS] = { "NEW THINGS TO THE BAG", UI_HELP("Gives Nei her five new"), UI_HELP("things.") },
    [TOOL_SCENES] = { "WATCH THE SCENES", UI_HELP("Shows the talks, the scenes"), UI_HELP("and the ending page.") },
    [TOOL_START_ANEW] = { "RESET POINTS", UI_HELP("Before Climatrol only."), UI_HELP("Keeps items and NG+ data.") },
};

/* Shows one of the scenes.  Returns 1 if the place has to be loaded again afterwards. */
static int watch_scene(void)
{
    enum { ALL_TALKS, AT_CLIMATROL, IN_THE_LABS, THE_PRESENT, THE_SWAP, ENDING_PAGE };
    static const char *const names[] = { "TALKS 1-19", "AT CLIMATROL", "IN THE LABS",
                                         "THE PRESENT", "THE SWAP", "PAGE IN THE ENDING" };
    int scene = ui_list(4, 4, 22, names, 6, 0);

    if (scene < 0)
        return 0;
    ui_restore(0, 0, 30, 20);
    ui_close();
    switch (scene) {
    case ALL_TALKS:
        for (int talk = 0; talk < TALKS; talk++)
            scene_talk(talks[talk].text, talk < TALKS_IN_PLACES ? HERO : talk - TALKS_IN_PLACES + RUDO);
        break;
    case AT_CLIMATROL: scene_together(); break;
    case IN_THE_LABS: scene_waking(); break;
    case THE_PRESENT: scene_talk(TEXT_GIFT, RUDO); break;
    case THE_SWAP: scene_talk(TEXT_TRADE, HERO); break;
    case ENDING_PAGE: {
        int state = ROUTE(ROUTE_STATE);
        ROUTE(ROUTE_STATE) = NEI_ALIVE;
        sc_light(0, 16, 0);
        ps2_page();
        ROUTE(ROUTE_STATE) = state;
        p2_reload();
        return 1;
    }
    }
    ui_open(2);
    return 0;
}

/* Debug point controls cannot rewind the story or remap owned items. */
static int can_reset_points(void)
{
    return ROUTE(ROUTE_STATE) == NEI_BEFORE && !CLIMATROL_OVER &&
           !(ROUTE(ROUTE_FLAGS) & FLAG_CLIMATROL_POINT);
}

static int reset_points(void)
{
    if (!can_reset_points())
        return 0;
    ROUTE(ROUTE_TALKS) = ROUTE(ROUTE_TALKS + 1) = ROUTE(ROUTE_TALKS + 2) = 0;
    ROUTE(ROUTE_FLAGS) &= ~FLAG_OPEN;
    return 1;
}

static void go_before_neifirst(void)
{
    CLIMATROL_OVER = 0;
    ROUTE(ROUTE_FLAGS) &= ~FLAG_CLIMATROL_POINT;
    G8(0xC735) = G8(0xC736) = 0;                          /* the events that lead to her */
    p2_go(PLACE_CLIMATROL_8F);
}

/* Scope rollback to this menu. Cover every character and equipped item,
 * party order, storage, Climatrol and saved route. No map changes allowed. */
static void snapshot(u8 *buf, int restore)
{
    static const u16 spans[][2] = {{0xC000, 512}, {0xC600, 64}, {0xC737, 1}, {0xC7E0, ROUTE_SIZE}};
    for (int s = 0; s < 4; s++)
        for (int i = 0; i < spans[s][1]; i++, buf++) {
            u32 a = spans[s][0] + i;
            if (restore)
                G8(a) = *buf;
            else
                *buf = G8(a);
        }
    if (restore)
        write_tables();
}

/* Probe the live eligibility predicate only. Never dispatch an event. */
static int check_rejections(void)
{
    u8 saved[ROUTE_SIZE], over = CLIMATROL_OVER;
    for (int i = 0; i < ROUTE_SIZE; i++)
        saved[i] = ROUTE(i);
    CLIMATROL_OVER = 0;
    ROUTE(ROUTE_FLAGS) = FLAG_OPEN;
    ROUTE(ROUTE_STATE) = NEI_BEFORE;
    ROUTE(ROUTE_TALKS) = ROUTE(ROUTE_TALKS+1) = 255;
    ROUTE(ROUTE_TALKS+2) = 3;
    int ok = !can_intervene();
    ROUTE(ROUTE_FLAGS) |= FLAG_CLIMATROL_POINT;
    ok &= !can_intervene();
    ROUTE(ROUTE_TALKS+2) = 7;
    ok &= !can_intervene();
    ROUTE(ROUTE_FLAGS) = FLAG_OPEN;
    ok &= can_intervene();
    CLIMATROL_OVER = 1;
    ok &= !can_intervene();
    ROUTE(ROUTE_STATE) = NEI_LAB;
    ok &= !nei_lab_ready(PLACE_PASEO);
    CLIMATROL_OVER = over;
    for (int i = 0; i < ROUTE_SIZE; i++)
        ROUTE(i) = saved[i];
    return ok;
}

int nei_debug(void)
{
    int tool = 0, saved = 0;
    u8 snap[512 + 64 + 1 + ROUTE_SIZE];

    nei_waits();
    for (;;) {
        ui_restore(0, 0, 30, 20);
        tool = ui_menu(1, 1, 26, tools, TOOLS, tool);
        if (tool < 0) {
            if (saved)
                snapshot(snap, 1);
            return 0;
        }
        if (saved && (tool == TOOL_CLIMATROL || tool == TOOL_SCENES)) {
            ui_say("Restore snapshot first.", 0);
            continue;
        }
        ui_restore(0, 0, 30, 20);

        switch (tool) {
        case TOOL_OPEN_WAY:
            ROUTE(ROUTE_FLAGS) |= FLAG_OPEN;
            ui_say("It was open already.", 0);
            break;
        case TOOL_ALL_TALKS:
            if (!can_reset_points()) {
                ui_say("Use a pre-Climatrol save.", 0);
                break;
            }
            ROUTE(ROUTE_FLAGS) |= FLAG_OPEN;
            ROUTE(ROUTE_TALKS) = ROUTE(ROUTE_TALKS + 1) = 0xFF;
            ROUTE(ROUTE_TALKS + 2) = 0x07;
            ui_say(nei_talks() == TALKS ? "19 qualifying points." : "Point setup failed.", "Answer No to Neifirst.");
            break;
        case TOOL_CLIMATROL:
            if (!can_reset_points()) {
                ui_say("Use a pre-Climatrol save.", 0);
                break;
            }
            go_before_neifirst();
            return 1;
        case TOOL_IN_LABS:
            if (!can_intervene()) {
                ui_say("Need 19 talks and Nei.", "Before Climatrol only.");
                break;
            }
            ROUTE(ROUTE_FLAGS) |= FLAG_CLIMATROL_POINT;
            CLIMATROL_OVER = 1;
            ROUTE(ROUTE_STATE) = NEI_WAKING;
            G16(PERSON(NEI) + P_HP) = 0;
            G16(PERSON(NEI) + P_TP) = 0;
            ui_say("20/20 points. Lab ready.", "Visit Paseo or wake now.");
            break;
        case TOOL_WAKE_NOW:
            if (!nei_route() || !CLIMATROL_OVER || nei_points() != NEI_POINTS_MAX ||
                ROUTE(ROUTE_STATE) != NEI_WAKING) {
                ui_say("Prepare the labs first.", 0);
                break;
            }
            ui_close();
            nei_wake_at(PLACE_PASEO);
            ui_open(2);
            break;
        case TOOL_EXCHANGE:
            if (ROUTE(ROUTE_STATE) != NEI_ALIVE || !is_in_party(NEI)) {
                ui_say("Bring revived Nei.", 0);
                break;
            }
            ui_close();
            nei_talk();
            ui_open(2);
            break;
        case TOOL_NEG_CASES:
            if (!is_in_party(NEI))
                ui_say("Bring Nei first.", 0);
            else
                ui_say(check_rejections() ? "Route checks passed." : "Route check failed.", 0);
            break;
        case TOOL_SNAPSHOT:
            snapshot(snap, saved);
            saved = !saved;
            ui_say(saved ? "Saved. B will restore." : "Snapshot restored.", 0);
            break;
        case TOOL_NEW_THINGS:
            if (!has_new_things()) {
                ui_say("Save Nei first.", 0);
                break;
            }
            for (int i = 0; i < NEW_THINGS; i++) {
                if (!p2_give(NEI, new_things[i].number)) {
                    ui_say("Bag full. Stopped here.", 0);
                    break;
                }
                if (i == NEW_THINGS - 1)
                    ui_say("Five items added.", 0);
            }
            break;
        case TOOL_SCENES:
            if (watch_scene())
                return 1;
            break;
        case TOOL_START_ANEW:
            if (reset_points())
                ui_say("Points reset.", "Items and NG+ data kept.");
            else
                ui_say("Use a pre-Climatrol save.", 0);
            break;
        }
    }
}
