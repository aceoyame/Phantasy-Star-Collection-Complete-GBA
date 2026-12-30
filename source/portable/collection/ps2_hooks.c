/* ps2_hooks.c - Phantasy Star II: the menus behind START, New Game Plus and Nei's way in the original program.  See hooks.h.  What the
 * options do is in ps2_options.c. */
#include "hooks.h"
#include "option_effects.h"
#include "ps2.h"
#include "ps2_nei.h"

/* in ingame/ */
int ps2_frame(int pressed);
u32 ps2_text(u32 address);
int ps2_home(void);
u32 ps2_window(u32 record, int window);
void ps2_menu_waits(void);
void ps2_ending(void);

u32 ps2_repaired_text(u32 address);           /* ps2_options.c */

#define BUTTONS_PRESSED G8(0xF603)
enum { START = 0x80 };

#define TEXT_NUMBER R16(0x0203D3E8)           /* read by ps2_nei.c */

/* Once a frame: the game wants to know whether START was pressed, for its pause. */
static void pause_check(void)
{
    if (!ps2_frame(BUTTONS_PRESSED & START))
        BUTTONS_PRESSED &= ~START;
}

/* A text begins, D0 = its number. */
static void text_number(void)
{
    TEXT_NUMBER = D0W;
}

/* The game has found the text, A1 = its address. */
static void text_address(void)
{
    u32 other = ps2_text(A1);

    if (!other)
        other = ps2_repaired_text(A1);
    if (other)
        A1 = other;
}

/* The party is put together at home.  "Climatrol is over" was asked, and Z is the answer: then Nei does not come along. */
static void home(void)
{
    FLAG_Z = !ps2_home();
}

/* A window opens: the game's own menu may have one more row. */
static void window(void)
{
    A1 = ps2_window(A1, D0W >> 3);
}

const struct Hook ps2_hooks[] = {
    { PS2_PAUSE, pause_check, WAITS },
    { PS2_TEXT_NUMBER, text_number },
    /* The waking scene opens modal windows and waits for player input. */
    { PS2_TEXT_ADDRESS, text_address, WAITS },
    /* After revival, the home prompt also waits for the player. */
    { PS2_HOME, home, WAITS },
    { PS2_ENDING, ps2_ending, WAITS },
    { PS2_LAST_PAGE, ps2_page, WAITS },
    { PS2_WINDOW, window },
    { PS2_MENU, ps2_menu_waits },
    { 0, 0 },
};

/* The cartridge image is not part of a stored state: ps2_things.c and ps2_options.c shall change it again. */
void ps2_state_restored(void)
{
    R32(0x0203C900) = 0;
    options_must_be_carried_out();
}

/* ingame/options.c calls this when NAMES has changed; here ps2_options_tick() finds out by itself. */
void ps2_write_names(void)
{
}
