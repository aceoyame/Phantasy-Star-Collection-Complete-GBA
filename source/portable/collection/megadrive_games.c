/* megadrive_games.c - see megadrive_games.h */
#include <string.h>
#include "../megadrive/megadrive.h"
#include "cartridge_saves.h"
#include "coroutine.h"
#include "gba_memory.h"
#include "megadrive_games.h"
#include "menu_layer.h"
#include "option_effects.h"
#include "ps3_effects.h"
#include "ps4_game.h"
#include "ui.h"

/* image, size and programs are made by build_portable.py */
#define GAME(name) name##_image, sizeof name##_image, &name##_program, &name##_driver_program
#define DECLARE(name, size)                                                                                            \
    extern const uint16_t name##_image[(size) / 2];                                                                    \
    extern const struct M68kProgram name##_program;                                                                    \
    extern const struct Z80Program name##_driver_program

#if HAS_PHANTASY_STAR_2
DECLARE(phantasy_star_2, 0xC0000);
#endif
#if HAS_PHANTASY_STAR_3
DECLARE(phantasy_star_3, 0xC0000);
#endif
#if HAS_PHANTASY_STAR_4
DECLARE(phantasy_star_4, 0x300000);
#endif

const struct MegaDriveGame megadrive_games[MEGADRIVE_GAMES] = {
#if HAS_PHANTASY_STAR_2
    [PHANTASY_STAR_2] = { GAME(phantasy_star_2), TWO_BUTTONS, .hooks = { ps2_hooks, ps2_option_hooks, ps2_name_hooks },
                          .state_restored = ps2_state_restored, .every_frame = ps2_options_tick },
#endif
#if HAS_PHANTASY_STAR_3
    [PHANTASY_STAR_3] = { GAME(phantasy_star_3), TWO_BUTTONS, .hooks = { ps3_hooks, ps3_option_hooks, ps3_tunnel_hooks, ps3_name_hooks },
                          .state_restored = options_must_be_carried_out, .every_frame = ps3_options_tick,
                          .own_room = PS3_OWN_ROOM_SIZE },
#endif
#if HAS_PHANTASY_STAR_4
    [PHANTASY_STAR_4] = { GAME(phantasy_star_4), THREE_BUTTONS_AND_L, .hooks = { ps4_hooks, ps4_option_hooks, ps4_name_hooks, ps4_world_hooks }, .state_restored = options_must_be_carried_out,
                          .every_frame = ps4_options_tick },
#endif
};

static int running_game;
uint16_t cartridge[LARGEST_CARTRIDGE / 2];

/* ---- hooks: see hooks.h ---------------------------------------------------------------------------------------------------------------- */

struct HookMemory hook_memory;
static int program_goes_elsewhere;

void go_on_at(uint32_t place)
{
    m68k.pc = place;
    program_goes_elsewhere = 1;
}

void call_routine(uint32_t routine, uint32_t then_go_on_at)
{
    PUSH_L(then_go_on_at);
    go_on_at(routine);
}

static const struct Hook *find_hook(uint32_t place)
{
    const struct Hook *const *table = megadrive_games[running_game].hooks;

    for (int i = 0; i < 4 && table[i]; i++)
        for (const struct Hook *hook = table[i]; hook->function; hook++)
            if (hook->place == place)
                return hook;
    return 0;
}

/* A function that may wait for the player runs up to its end, or until it waits for the next picture. */
static int run_waiting_hook(const struct Hook *hook)
{
    static uint32_t held_at;                  /* where a waiting function holds the program */
    static long held_since;                   /* frame */

    program_goes_elsewhere = 0;
    if (!coroutine_waits())
        coroutine_start(hook->function);
    else if (hook->place != held_at)          /* an interrupt has come by here, while the program is held at another place */
        return 0;
    else if (md.frame != held_since)
        coroutine_go_on();
    held_at = hook->place;
    held_since = md.frame;
    return coroutine_waits() ? md_wait_here(hook->place) : program_goes_elsewhere;
}

/* The translated program is at one of the places.  Returns 1 if it shall go on at another one, m68k.pc. */
static int run_hook(uint32_t place)
{
    const struct Hook *hook = find_hook(place);

    if (!hook)                                /* a name in programs.py without a function */
        return 0;
    if (hook->kind == WAITS)
        return run_waiting_hook(hook);
    program_goes_elsewhere = 0;
    hook->function();
    return program_goes_elsewhere;
}

const uint16_t *original_cartridge(void)
{
    return megadrive_games[running_game].image;
}

/* ---- running ------------------------------------------------------------------------------------------------------------------------- */

void megadrive_start(int number)
{
    const struct MegaDriveGame *game = &megadrive_games[number];

    running_game = number;
    coroutine_stop();
    gba_memory_clear();
    memset(&remembered, 0, sizeof remembered);
    memset(&hook_memory, 0, sizeof hook_memory);
    memset(&ps4_wish, 0, sizeof ps4_wish);
    ui_layer_clear();
    scene_clear();
    ps4_page_clear();
    memcpy(cartridge, game->image, game->size);
    md_reset(cartridge, game->size + game->own_room, game->program, game->driver);
    if (game->hooks[0])
        md_set_hook(run_hook);
    md_use_battery();
    saves_to_cartridge(number, md.battery);
}

unsigned char megadrive_buttons(unsigned gba_buttons, enum Controller controller)
{
    static const struct {
        unsigned gba, console;
    } names[] = { { K_UP, MD_UP }, { K_DOWN, MD_DOWN }, { K_LEFT, MD_LEFT }, { K_RIGHT, MD_RIGHT }, { K_A, MD_C }, { K_B, MD_B },
                  { K_R, MD_A }, { K_START, MD_START } };
    unsigned char buttons = controller == THREE_BUTTONS_AND_L && gba_buttons & K_L ? MD_A : 0;

    for (unsigned i = 0; i < sizeof names / sizeof *names; i++)
        if (gba_buttons & names[i].gba)
            buttons |= names[i].console;
    if (controller == TWO_BUTTONS)
        buttons = buttons & MD_B ? buttons | MD_A : buttons & ~MD_A;
    return buttons;
}

int megadrive_run_frame(unsigned buttons, uint32_t *picture, int16_t *sound)
{
    int samples, menu_is_open = coroutine_waits();

    if (!menu_is_open && megadrive_games[running_game].every_frame)
        megadrive_games[running_game].every_frame();
    gba_buttons = buttons;
    md_draws = picture_is_wanted;
    samples = md_run_frame(megadrive_buttons(menu_is_open ? 0 : buttons, megadrive_games[running_game].controller), picture, sound);
    if (coroutine_waits()) {
        scene_draw(picture);
        ui_layer_draw(picture);
        scene_draw_light(picture);
        ps4_page_draw(picture);
    }
    if (md_battery_is_ready())
        saves_from_cartridge(running_game, md.battery);
    return samples;
}

int megadrive_visit_state(Visit *visit)
{
    md_visit_state(visit);
    gba_memory_visit(visit);
    visit(&remembered, sizeof remembered);
    visit(&hook_memory, sizeof hook_memory);
    visit(&ps4_wish, sizeof ps4_wish);
    return !coroutine_waits();                /* nobody can store where a menu stands */
}

void megadrive_state_restored(void)
{
    md_state_restored();
    if (megadrive_games[running_game].state_restored)
        megadrive_games[running_game].state_restored();
}
