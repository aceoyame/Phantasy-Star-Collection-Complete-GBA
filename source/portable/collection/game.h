/* game.h - what collection.c knows of a game. */
#ifndef GAME_H
#define GAME_H
#include <stddef.h>
#include <stdint.h>

/* The games take their programs, pictures and texts from the ROM: size bytes from this place on, which stay where they are. */
const uint8_t *rom_at(uint32_t place, uint32_t size);

typedef void Visit(void *memory, size_t size);

struct Game {
    const char *title, *machine;              /* as the lists show them */
    int on_first_page;                        /* of the lists; the others are behind MORE GAMES */
    int number;                               /* for start() */
    int width, height;                        /* of the picture */
    void (*start)(int number);                /* 0: this game cannot be played here yet */

    /* One frame with these buttons (gba_memory.h).  Writes the picture, 0xBBGGRR, and the sound, left and right.  Returns the
     * number of samples. */
    int (*run_frame)(unsigned buttons, uint32_t *picture, int16_t *sound);

    /* Calls visit() for every piece of memory in which the state of the machine is.  Returns 0 if that is not possible now. */
    int (*visit_state)(Visit *visit);
    void (*state_restored)(void);             /* after visit() has written into them; may be 0 */
};

extern const struct Game games[];             /* ends with a title that is 0 */

extern int picture_is_wanted;                /* 0: a slow computer leaves this picture out; the games may skip the work for it */
int collection_main_game(void);               /* the number of the running game, 1 to 4, or 0 */

/* launcher.c: the title page and the lists */
enum { LAUNCHER_WIDTH = 240, LAUNCHER_HEIGHT = 160 };
void launcher_start(void);
const struct Game *launcher_run_frame(unsigned buttons, uint32_t *picture);    /* returns the game that the player has chosen, or 0 */
void pause_draw(uint32_t *picture, int picture_width, int picture_height, int quit_is_chosen);         /* over the picture of a game */
#endif
