/* hooks.h - where the collection has changed the original programs of II, III and IV.
 *
 * programs.py lists places in these programs, and the translated program calls hook() in megadrive_games.c when it comes to one of
 * them, before it carries out the instruction there.  Each place has a function in ps2_hooks.c, ps2_options.c, ps3_hooks.c and so on, which
 * does what the GBA version does there.  The registers of the 68000 have their names (m68k.h), and its memory is read with G8() and G16()
 * (gba_memory.h). */
#ifndef HOOKS_H
#define HOOKS_H
#include <stdint.h>
#include "originals.h"                        /* made by build_portable.py: names of the places */

struct Hook {
    uint32_t place;
    void (*function)(void);

    /* WAITS: it may open a menu and wait for the player.  As long as it waits, the game stands still at its place, only its interrupts go
     * on, and with them the music. */
    enum { RETURNS_AT_ONCE, WAITS } kind;
};
extern const struct Hook ps2_hooks[], ps2_option_hooks[], ps2_name_hooks[];              /* the last one has no function */
extern const struct Hook ps3_hooks[], ps3_option_hooks[], ps3_tunnel_hooks[], ps3_name_hooks[];
extern const struct Hook ps4_hooks[], ps4_option_hooks[], ps4_name_hooks[], ps4_world_hooks[];

/* The program goes on at another place, or calls a routine first.  The last thing that a function does. */
void go_on_at(uint32_t place);
void call_routine(uint32_t routine, uint32_t then_go_on_at);

/* What the functions have to remember, a part of a stored state. */
extern struct HookMemory {
    uint8_t options_carried_out[16];          /* the record for which the cartridge was changed; 0 = it was not */
    uint8_t tower_text_was_shown;             /* II */
    uint8_t windows_show_japanese;            /* II: names */
} hook_memory;

void ps2_state_restored(void);                /* the game goes on from a stored state */

/* Once a frame: carry out what has changed in the options. */
void ps2_options_tick(void);
void ps2_names_tick(void);                    /* called by ps2_options_tick() */
void ps3_options_tick(void);
void ps3_names_tick(void);
void ps4_options_tick(void);
void ps4_world_tick(void);                    /* called by ps4_options_tick() */
void ps4_names_tick(void);                    /* called by ps4_options_tick() */
#endif
