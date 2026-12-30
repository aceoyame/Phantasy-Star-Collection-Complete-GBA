/* start.c - the START button in the field of Phantasy Star II and III: options, debug menu, New Game Plus;
 * and one more row in II's own menu: TALK.
 *
 * Both games ask once a frame, in every part of the game, whether START was pressed.  hooks_ps2_ps3.s leads that question here.
 * The answer is 0 if START was used up, or the button as it was, so that the old pause window opens (battles, shops, scenes).
 *
 * START often comes in the middle of a step, when the picture stands between two letters.  Then it is remembered for up to
 * 40 frames, until the step is finished. */
#include "ui.h"
#include "dungeon_map.h"
#include "ui_layer.h"
#include "options.h"
#include "ps2.h"
#include "ps3.h"
#include "clear.h"
#include "build_kind.h"
#include "ps2_nei.h"
#ifdef GENERATIONS
#include "generations.h"
#else
#define script_is_new(game) 0
#define IN_SECTION(name)
#endif

/* ---- START remembered during a step ---- */

#define PENDING R32(0x0203D3F4)                           /* PENDING_MARK + frames left */
enum { PENDING_MARK = 0x50450000, PENDING_FRAMES = 40 };

static int is_pending(void)
{
    return PENDING >> 16 == PENDING_MARK >> 16;
}

/* Remembers START, or counts down.  Returns 0: the button is used up. */
static int try_later(int pressed)
{
    u32 frames = pressed ? PENDING_FRAMES : PENDING & 0xFFFF;

    PENDING = frames ? PENDING_MARK | (frames - 1) : 0;
    return 0;
}

static int leave_to_the_game(int pressed)
{
    PENDING = 0;
    return pressed;
}

/* ---- may a window open now? ---- */

/* The picture stands on whole letters, give or take a line.  During a step this comes within eight lines. */
static int is_aligned(int game)
{
    int x, y;

    ui_scroll(game, &x, &y);
    return ((x + 1) & 7) < 3 && ((y + 1) & 7) < 3;
}

/* PSII.  F600 is the part of the game that runs, C710 the event, F734 is set during a change of place, CD10 and DE58 while
 * a text or a shop is on the screen; the others belong to its windows.  All are 0 while the hero can walk. */
enum { PS2_PART_FIELD = 0x0C };

static int ps2_story_goes_on(void)
{
    return G16(0xCD10) | G16(0xDE58) | G8(0xC710) | G16(0xF734);
}

/* the conditions under which PSII opens its own command window */
int ps2_idle(void)
{
    return !(G16(0xDE70) | G16(0xDE10) | G16(0xDE54) | G16(0xF750) | ps2_story_goes_on()) && is_aligned(2);
}

/* PSIII: titles, opening story, battles and ending are other parts of the game; START works there as it always did */
static int ps3_in_field(void)
{
    int part = G16(0xD012), step = G16(0xD014), window = G8(0xD284);

    return part == 0x10 && step == 4 && window == 0xFF;
}

/* ---- the menu ---- */

enum { ITEM_OPTIONS, ITEM_DEBUG, ITEM_PLUS };

/* START opens the options.  If the game has more to offer, it opens a list first. */
static void show_menu(int game, int finished_bit)
{
    const char *names[3];
    int items[3], count = 0, selected = 0;

    names[count] = "OPTIONS";
    items[count++] = ITEM_OPTIONS;
    if (game == 2 ? ps2_canplus() : ps3_canplus()) {
        names[count] = "NEW GAME PLUS";
        items[count++] = ITEM_PLUS;
    }
    if (debug_is_open(finished_bit)) {
        names[count] = "DEBUG";
        items[count++] = ITEM_DEBUG;
    }
    if (count == 1) {
        opt_page(game);
        return;
    }

    for (;;) {
        ui_restore(0, 0, 30, 20);
        selected = ui_list(1, 1, 18, names, count, selected);
        if (selected < 0)
            return;
        ui_restore(0, 0, 30, 20);
        switch (items[selected]) {
        case ITEM_OPTIONS:
            opt_page(game);
            break;
        case ITEM_PLUS:
            if (game == 2 ? ps2_plus() : ps3_plus())
                return;
            break;
        case ITEM_DEBUG:
            if (game == 2 ? ps2_debug() : ps3_debug())
                return;
            break;
        }
    }
}

/* ---- one more row in II's own menu, below EQP ---- */

/* The menu code has no room for this any more; with GENERATIONS it stands in another (link_generations.ld).
 *
 * TALK with Script: Generations.  With the original script the menu is that of the game. */
static IN_SECTION(".menu_2") const char *more_row(void)
{
    return script_is_new(2) ? "TALK" : 0;
}

/* The game looks up a window in a table: place in the picture, address of its text, width - 1 and height - 1.  The text has the cells
 * between the left and the right edge, line by line.  Returns another record for the menu, with a text that has one more row. */
#ifdef PORTABLE                                           /* the original has an empty line between two rows, and other places */
enum { MENU_PLACE = 0x4082, MENU_TEXT = 0x13B08, MENU_STEP = 2 };
#define MENU_LETTER(i) OWN_TEXT2(8 + (i))
#define MENU_LETTERS   (OWN_TEXT2_ADDRESS + 8)
#define OLD_LETTER(i)  CARTRIDGE8(MENU_TEXT + (i))
#else                                                     /* where ITEM and TECH make their windows: nobody needs it before that */
enum { MENU_PLACE = 0x420A, MENU_TEXT = 0x3026, MENU_STEP = 1 };
#define MENU_LETTER(i) G8(0x8000 + (i))
#define MENU_LETTERS   0x00FF8000u
#define OLD_LETTER(i)  P2ROM(MENU_TEXT + (i))
#define PLACE_OF_WINDOW R32(0x020162CC)
#endif
enum { MENU_WINDOW = 1, MENU_ROWS = 5, MENU_WIDTH = 7, LETTER_BOX = 0xB4, LETTER_EMPTY = 0x26, LETTER_A = 0x27, LETTER_EDGE = 0xBE };

IN_SECTION(".menu_2") u32 ps2_window(u32 record, int window)
{
    const char *name = more_row();

    if (window != MENU_WINDOW || !name)
        return record;

    enum { OLD = MENU_WIDTH * (1 + MENU_ROWS * MENU_STEP - (MENU_STEP - 1)), NEW = OLD + MENU_WIDTH * MENU_STEP };
    for (int i = 0; i < OLD; i++)
        MENU_LETTER(i) = OLD_LETTER(i);
    for (int i = OLD; i < NEW; i++)
        MENU_LETTER(i) = LETTER_EMPTY;
    MENU_LETTER(NEW - MENU_WIDTH) = LETTER_BOX;
    MENU_LETTER(NEW - MENU_WIDTH + 1) = LETTER_BOX + 1;
    for (int i = 0; name[i]; i++)
        MENU_LETTER(NEW - MENU_WIDTH + 2 + i) = name[i] - 'A' + LETTER_A;
    for (int i = NEW; i < NEW + MENU_WIDTH; i++)
        MENU_LETTER(i) = LETTER_EDGE;

#ifndef PORTABLE
    /* The GBA version has places and sizes of its own, and reads these: +2 column, +4 line, +6 width - 1, +8 height - 1. */
    static const u16 place[8] = { 0x4000, 5, 4, MENU_WIDTH + 1, NEW / MENU_WIDTH, 1, 1, 0 };
    PLACE_OF_WINDOW = (u32)place;
#endif
    static const u8 mine[8] = { MENU_PLACE >> 8, MENU_PLACE & 255, MENU_LETTERS >> 24, MENU_LETTERS >> 16 & 255, MENU_LETTERS >> 8 & 255,
                         MENU_LETTERS & 255, MENU_WIDTH + 1, NEW / MENU_WIDTH };
    for (int i = 0; i < 8; i++)
        OWN_TEXT2(i) = mine[i];
    return OWN_TEXT2_ADDRESS;
}

#define PENDING_TALK 0x50540000u                          /* in PENDING: this + frames left */

/* Once a frame while the menu waits for a choice.  The game would jump somewhere with a sixth row; so for it that was "no", which closes
 * the menu, and the talk begins as soon as that is done. */
IN_SECTION(".menu_2") void ps2_menu_waits(void)
{
    enum { WINDOWS_OPEN = 0xDE04, CURSORS = 0xE000, CURSOR = 64, CHOSEN = 0xDE50, BUTTONS = 0xF603, YES = 0x20, NO = 0x10, FRAMES = 90 };
    u32 last = CURSORS - CURSOR + CURSOR * G16(WINDOWS_OPEN) + 0x33;

    if (!more_row())
        return;
    if (G8(last) == MENU_ROWS - 1)
        G8(last) = MENU_ROWS;
    if (G8(CHOSEN) == MENU_ROWS && G8(BUTTONS) & YES) {
        G8(BUTTONS) = (G8(BUTTONS) & ~YES) | NO;
        PENDING = PENDING_TALK | FRAMES;
    }
}

/* PSII sets this to 1 when the interrupt may do its part of the work for the next picture. */
#define PS2_WORK_ALLOWED R32(0x02038000)

static void ps2_talk(void)
{
    u32 work_allowed = PS2_WORK_ALLOWED;

    PENDING = 0;
    PS2_WORK_ALLOWED = 0;
    ui_open(2);
#ifdef GENERATIONS
    gen2_talk();
#endif
    ui_close();
    PS2_WORK_ALLOWED = work_allowed;
}

static int ps2_start(int pressed)
{
    if (G8(0xF600) != PS2_PART_FIELD)
        return leave_to_the_game(pressed);
    if (!ps2_idle())
        return ps2_story_goes_on() ? leave_to_the_game(pressed) : try_later(pressed);

    u32 work_allowed = PS2_WORK_ALLOWED;
    PENDING = 0;
    PS2_WORK_ALLOWED = 0;
    ui_open(2);
    ui_beep(0);
    show_menu(2, CLR_PS2);
    write_tables();                                       /* the options may have changed */
    ui_close();
    PS2_WORK_ALLOWED = work_allowed;
    return 0;
}

static int ps3_start(int pressed)
{
    if (!ps3_in_field())
        return leave_to_the_game(pressed);
    if (!is_aligned(3))
        return try_later(pressed);

    PENDING = 0;
    ui_open(3);
    show_menu(3, CLR_PS3);
    ui_close();
    return 0;
}

/* ---- called by hooks_ps2_ps3.s once a frame; pressed = START, as the game has read it ---- */

/* Edge latch in unused UI bookkeeping RAM; never opens over a modal window. */
static int map_frame(int game, int field, int idle)
{
    #define MAP_PENDING R8(0x0203D3FC)
    #define MAP_HELD R8(0x0203D3FD)
    int held = !!(hw_keys() & K_L);
    if (!field || !dungeon_map_enabled(game) || !dungeon_map_is_dungeon(game)) {
        MAP_PENDING = 0;
        MAP_HELD = held;
        return 0;
    }
    if (held && !MAP_HELD) MAP_PENDING = 40;
    MAP_HELD = held;
    if (!idle) {
        if (MAP_PENDING) MAP_PENDING--;
        return 0;
    }
    dungeon_map_visit(dungeon_map_position(game));
    if (!MAP_PENDING) return 0;
    MAP_PENDING = 0;
    u32 allowed = game == 2 ? PS2_WORK_ALLOWED : 0;
    if (game == 2) PS2_WORK_ALLOWED = 0;
    ui_open(game);
    dungeon_map_show23(game);
    ui_close();
    if (game == 2) PS2_WORK_ALLOWED = allowed;
    return 1;
}
int ps2_frame(int pressed)
{
    int field = G8(0xF600) == PS2_PART_FIELD && !ps2_story_goes_on();
    if (map_frame(2, field, field && ps2_idle())) return 0;
    if (PENDING >> 16 == PENDING_TALK >> 16) {
        PENDING -= 1;
        if (field && ps2_idle()) {
            ps2_talk();
            return 0;
        }
        if (!(PENDING & 0xFFFF))
            PENDING = 0;
    }
    ps2_tick();
    return pressed || is_pending() ? ps2_start(pressed) : 0;
}

int ps3_frame(int pressed)
{
    int field = ps3_in_field();
    int idle = field && is_aligned(3);
    if (map_frame(3, field, idle)) return 0;
    if (idle) ps3_tick();
    return pressed || is_pending() ? ps3_start(pressed) : 0;
}
