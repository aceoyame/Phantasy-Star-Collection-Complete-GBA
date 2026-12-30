/* collection.h - all games together as one machine: the title page, the lists of the games, then the chosen game.
 *
 * It knows nothing of windows, files or keyboards.  A program around it (front/) puts the ROM of the collection and the save file
 * into memory, calls collection_start() once and then collection_run_frame() again and again. */
#ifndef COLLECTION_H
#define COLLECTION_H
#include <stddef.h>
#include <stdint.h>

enum {
    COLLECTION_SIZE = 0x2000000,              /* bytes of the ROM */
    GBA_SAVE_SIZE = 0x8000,                   /* the save memory of the GBA version, with the same contents */
    SAVE_SIZE = GBA_SAVE_SIZE + 0x800,        /* behind it: two more saves of II, for which the GBA version has no room */
    MOST_WIDTH = 320,
    MOST_HEIGHT = 224,
    MOST_PIXELS = MOST_WIDTH * MOST_HEIGHT,
    SAMPLES_PER_SECOND = 44100,
    MOST_SAMPLES = 2048                       /* in one frame, left and right */
};
#define FRAMES_PER_SECOND 59.9227             /* of all machines whose games are in the collection */

/* The memory that a battery keeps on the cartridge.  It is always up to date: store it whenever you like. */
extern uint8_t save_memory[SAVE_SIZE];

struct Frame {
    int width, height;                        /* of the picture: rows without a gap, 0xBBGGRR */
    int samples;
};

/* buttons: those of the GBA, see gba_memory.h.  rom: 32 MB, has to stay in memory.  save_memory: filled with FF if there is no save.
 * picture: what was drawn there in the last frame has to be there still, because PAUSE shows it again.  0: nobody will look at this frame,
 * and it need not be drawn; everything else is as always. */
int collection_rom_layout_ok(const uint8_t *rom, size_t size);
void collection_start(const uint8_t *rom);
void collection_use_rom(const uint8_t *rom);  /* only that, for tests of single games */
/* For a computer without so much memory: read(place, size) brings these bytes of the ROM, which then stay where they are (front/
 * rom_from_card.c).  Whether it is the right ROM is the caller's question. */
void collection_start_from(const uint8_t *(*read)(uint32_t place, uint32_t size));
uint32_t collection_expected_crc32(void);     /* of the ROM for which this program was made; 0: not known */
struct Frame collection_run_frame(unsigned buttons, uint32_t *picture, int16_t *sound);

void collection_leave_game(void);             /* back to the lists */
void collection_end(void);                    /* at the end of the program */
const char *collection_running_game(void);    /* its title; 0: the lists are shown */

/* Everything that a running game knows, to go on from here later.  It fits only the same version of this program.  Both return 0
 * if it is not possible: in the lists, while the save menu of a text adventure is open, or if the state is of another version. */
size_t collection_state_size(void);
/* Checked entry points for external buffers. The legacy wrappers below require
 * a caller-allocated buffer of collection_state_size() bytes. */
int collection_store_state_checked(uint8_t *state, size_t size);
int collection_restore_state_checked(const uint8_t *state, size_t size);
int collection_store_state(uint8_t *state);
int collection_restore_state(const uint8_t *state);
#endif
