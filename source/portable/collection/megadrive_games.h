/* megadrive_games.h - Phantasy Star II, III and IV as they were on the Mega Drive.
 *
 * The collection for the GBA holds these games in a form of its own.  Here the original programs are translated.  Their cartridge
 * images are not in this project: build_portable.py takes them from the folder originals/ and puts them into the program.  Without
 * an image, a game is shown in the list but cannot be played. */
#ifndef MEGADRIVE_GAMES_H
#define MEGADRIVE_GAMES_H
#include <stdint.h>
#include "game.h"
#include "hooks.h"
#include "originals.h"                        /* made by build_portable.py: HAS_PHANTASY_STAR_2 and so on, 0 or 1 */

enum MegaDriveNumber { PHANTASY_STAR_2, PHANTASY_STAR_3, PHANTASY_STAR_4, MEGADRIVE_GAMES };

struct M68kProgram;
struct Z80Program;

/* What the buttons of the GBA stand for.  THREE: A is the C button of the Mega Drive, B is B, and R is A; in the second kind L is A, too.
 * TWO: A is C, and B is both others; the programs of II and III are changed for it (TWO_BUTTONS_2 in programs.py). */
enum Controller { THREE_BUTTONS, THREE_BUTTONS_AND_L, TWO_BUTTONS };

struct MegaDriveGame {
    const uint16_t *image;                    /* 16 bit words of this computer; 0: not in this build */
    uint32_t size;                            /* bytes */
    const struct M68kProgram *program;
    const struct Z80Program *driver;          /* the program for the Z80 */
    enum Controller controller;
    const struct Hook *hooks[4];              /* tables, the last ones may be 0 */
    void (*state_restored)(void);             /* may be 0 */
    void (*every_frame)(void);                /* before each picture, but not while a menu holds the program; may be 0 */
    uint32_t own_room;                        /* bytes behind the image, for what our own code wants to show the program */
};
extern const struct MegaDriveGame megadrive_games[MEGADRIVE_GAMES];

/* The cartridge of the running game is a copy that can be changed.  Words in the byte order of this computer. */
enum { LARGEST_CARTRIDGE = 0x300000 };
extern uint16_t cartridge[LARGEST_CARTRIDGE / 2];
const uint16_t *original_cartridge(void);     /* without the changes */
#define CARTRIDGE8(address)  M68K_BYTE(cartridge, address)
#define CARTRIDGE16(address) cartridge[(address) >> 1]
#define CARTRIDGE32(address) ((uint32_t)CARTRIDGE16(address) << 16 | CARTRIDGE16((address) + 2))         /* only for reading */

unsigned char megadrive_buttons(unsigned gba_buttons, enum Controller controller);                /* as megadrive.h wants them */

/* for games.c, see game.h */
void megadrive_start(int number);
int megadrive_run_frame(unsigned buttons, uint32_t *picture, int16_t *sound);
int megadrive_visit_state(Visit *visit);
void megadrive_state_restored(void);
#endif
