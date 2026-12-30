/* collection.c - see collection.h */
#include <string.h>
#include "collection.h"
#include "coroutine.h"
#include "game.h"
#include "gba_memory.h"
#include "build_kind.h"
#include "adventures.h"

static const uint8_t *whole_rom;              /* or, if it is not in memory: */
static const uint8_t *(*read_rom)(uint32_t place, uint32_t size);
uint8_t save_memory[SAVE_SIZE];
static const struct Game *running;            /* 0: the lists */

/* ---- PAUSE: SELECT stops the game, as in the GBA version ---- */

enum { LARGEST_PICTURE = 320 * 240 };
static struct {
    int is_open, quit_is_chosen;
    unsigned before;                          /* buttons */
    unsigned not_yet;                         /* buttons that the game does not see until they are released */
} pause_window;
static uint32_t last_picture[LARGEST_PICTURE];        /* while PAUSE is open; otherwise frames go there that nobody wants to see */
static const uint32_t *shown;                 /* the last one that somebody has seen */
static struct Frame last_frame;
int picture_is_wanted = 1;

/* Reject out-of-range table addresses before the desktop loader opens any
 * save files or derives host pointers. This is a structural check, not a
 * cryptographic identity check of the collection. */
static uint32_t little32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* Build-time/runtime inputs must agree. Uses a small stack-local table;
 * no zlib dependency for native Windows or libretro builds. */
#ifdef PSC_COLLECTION_CRC32
static uint32_t collection_crc32(const uint8_t *p, size_t size)
{
    uint32_t table[256];
    for (unsigned i = 0; i < 256; i++) {
        uint32_t crc = i;
        for (int bit = 0; bit < 8; bit++)
            crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
        table[i] = crc;
    }
    uint32_t crc = 0xffffffffu;
    while (size--)
        crc = table[(crc ^ *p++) & 255u] ^ (crc >> 8);
    return ~crc;
}
#endif

int collection_rom_layout_ok(const uint8_t *rom, size_t size)
{
    if (!rom || size != COLLECTION_SIZE)
        return 0;
#ifdef PSC_COLLECTION_CRC32
    if (collection_crc32(rom, size) != PSC_COLLECTION_CRC32)
        return 0;
#endif
    for (unsigned game = 0; game < ADVENTURES; game++) {
        if (!TA_AVAILABLE(game))
            continue;
        uint32_t table = little32(rom + ADVENTURE_DIR_OFFSET + ADVENTURE_DIR_ENTRY * game + 4) - ADVENTURE_ROM_BASE;
        if ((table & 3) || table > size - 4 * (ADVENTURE_SIZE / ADVENTURE_PIECE_SIZE))
            return 0;
        for (unsigned piece = 0; piece < ADVENTURE_SIZE / ADVENTURE_PIECE_SIZE; piece++) {
            uint32_t address = (little32(rom + table + 4 * piece) & ~1u) - ADVENTURE_ROM_BASE;
            if (address > size - ADVENTURE_PIECE_SIZE)
                return 0;
        }
    }
    return 1;
}

uint32_t collection_expected_crc32(void)
{
#ifdef PSC_COLLECTION_CRC32
    return PSC_COLLECTION_CRC32;
#else
    return 0;
#endif
}

const uint8_t *rom_at(uint32_t place, uint32_t size)
{
    return whole_rom ? whole_rom + place : read_rom(place, size);
}

static void begin(void)
{
    enum { MENU_CODE = 0xB81160, MENU_CODE_END = 0xB9015B };          /* where build_kind.c looks */

    psc_portable_set_build_kind(rom_at(MENU_CODE, MENU_CODE_END - MENU_CODE) - MENU_CODE);
    running = 0;
    launcher_start();
}

void collection_use_rom(const uint8_t *rom)
{
    whole_rom = rom;
}

void collection_start(const uint8_t *rom)
{
    collection_use_rom(rom);
    begin();
}

void collection_start_from(const uint8_t *(*read)(uint32_t place, uint32_t size))
{
    whole_rom = 0;
    read_rom = read;
    begin();
}

void collection_leave_game(void)
{
    coroutine_stop();                         /* a menu may be open */
    pause_window.is_open = 0;
    running = 0;
}

void collection_end(void)
{
    coroutine_end();
}

const char *collection_running_game(void)
{
    return running ? running->title : 0;
}

int collection_main_game(void)
{
    enum { MAIN_GAMES = 4 };

    return running && running - games < MAIN_GAMES ? (int)(running - games) + 1 : 0;
}

/* Returns 1 while the window is open. */
static int run_pause(unsigned *buttons, uint32_t *picture, int16_t *sound)
{
    unsigned pressed = *buttons & ~pause_window.before;

    pause_window.before = *buttons;
    pause_window.not_yet &= *buttons;
    if (!pause_window.is_open) {
        *buttons &= ~(pause_window.not_yet | K_SELECT);
        if (!(pressed & K_SELECT) || !last_frame.width)
            return 0;
        pause_window.is_open = 1;
        pause_window.quit_is_chosen = 0;
        memcpy(last_picture, shown, last_frame.width * last_frame.height * sizeof *picture);
    } else if (pressed & (K_UP | K_DOWN)) {
        pause_window.quit_is_chosen ^= 1;
    } else if (pressed & (K_A | K_B | K_START | K_SELECT)) {
        pause_window.is_open = 0;
        pause_window.not_yet = *buttons;
        if (pause_window.quit_is_chosen && pressed & (K_A | K_START)) {
            collection_leave_game();
            launcher_start();
        }
    }
    if (picture) {
        memcpy(picture, last_picture, last_frame.width * last_frame.height * sizeof *picture);
        if (pause_window.is_open)
            pause_draw(picture, last_frame.width, last_frame.height, pause_window.quit_is_chosen);
        shown = picture;
    }
    memset(sound, 0, last_frame.samples * 2 * sizeof *sound);
    return 1;
}

static struct Frame run_launcher(unsigned buttons, uint32_t *picture, int16_t *sound)
{
    struct Frame frame = { LAUNCHER_WIDTH, LAUNCHER_HEIGHT, (int)(SAMPLES_PER_SECOND / FRAMES_PER_SECOND) };

    memset(sound, 0, frame.samples * 2 * sizeof *sound);
    running = launcher_run_frame(buttons, picture);
    if (running) {
        running->start(running->number);
        memset(&pause_window, 0, sizeof pause_window);
        pause_window.before = pause_window.not_yet = buttons;
        last_frame.width = 0;
    }
    return frame;
}

struct Frame collection_run_frame(unsigned buttons, uint32_t *picture, int16_t *sound)
{
    if (!running)
        return run_launcher(buttons, picture ? picture : last_picture, sound);

    if (run_pause(&buttons, picture, sound))
        return last_frame;
    struct Frame frame = { running->width, running->height, 0 };
    picture_is_wanted = picture || !last_frame.width;     /* the first one is always drawn */
    frame.samples = running->run_frame(buttons, picture ? picture : last_picture, sound);
    if (picture || !last_frame.width)
        shown = picture ? picture : last_picture;
    last_frame = frame;
    return frame;
}

/* ---- states: a number that says which game it is, the save memory, then the pieces of memory of the game -------------------------- */

static size_t position;                       /* in the state */
static uint8_t *state_to_write;
static const uint8_t *state_to_read;

static void count(void *memory, size_t size)
{
    (void)memory;
    position += size;
}

static void store(void *memory, size_t size)
{
    memcpy(state_to_write + position, memory, size);
    position += size;
}

static void restore(void *memory, size_t size)
{
    memcpy(memory, state_to_read + position, size);
    position += size;
}

/* A stored state begins with this.  A state that was made by another version of this program must not be read. */
struct StateHead {
    uint32_t version, game, size;
};
enum { STATE_VERSION = 2 };                   /* add one if the contents of a state change, but not its size */

/* The size is in position afterwards. */
static int visit_all(Visit *visit, const struct Game *game)
{
    position = sizeof(struct StateHead);
    visit(save_memory, sizeof save_memory);
    return game->visit_state(visit);
}

size_t collection_state_size(void)
{
    size_t most = 0;

    for (const struct Game *game = games; game->title; game++)
        if (game->start) {
            visit_all(count, game);
            most = position > most ? position : most;
        }
    return most;
}

int collection_store_state_checked(uint8_t *state, size_t size)
{
    size_t maximum = collection_state_size();
    if (!state || size < maximum || !running || !visit_all(count, running) ||
        position > maximum || position > UINT32_MAX)
        return 0;
    size_t used = position;
    state_to_write = state;
    if (!visit_all(store, running) || position != used)
        return 0;
    /* The frontend advertises the largest state, even for smaller games. */
    memset(state + used, 0, maximum - used);
    struct StateHead head = { STATE_VERSION, running - games, used };
    memcpy(state, &head, sizeof head);
    return 1;
}

int collection_restore_state_checked(const uint8_t *state, size_t size)
{
    struct StateHead head;
    if (!state || size < sizeof head)
        return 0;
    uint32_t number_of_games = 0;

    while (games[number_of_games].title)
        number_of_games++;
    memcpy(&head, state, sizeof head);
    if (head.version != STATE_VERSION || head.game >= number_of_games || !games[head.game].start)
        return 0;
    visit_all(count, &games[head.game]);
    if (head.size != position || head.size > size)
        return 0;
    coroutine_stop();
    running = &games[head.game];
    running->start(running->number);
    /* The displayed frame and input latches belong to the discarded
     * timeline (possibly another game). Do not open PAUSE until the
     * restored machine has produced its own first picture. */
    memset(&pause_window, 0, sizeof pause_window);
    last_frame = (struct Frame){0};
    state_to_read = state;
    visit_all(restore, running);
    if (running->state_restored)
        running->state_restored();
    return 1;
}

/* The original API requires a collection_state_size()-byte caller buffer;
 * length-aware frontends must use the checked variants instead. */
int collection_store_state(uint8_t *state)
{
    return collection_store_state_checked(state, collection_state_size());
}

int collection_restore_state(const uint8_t *state)
{
    return collection_restore_state_checked(state, collection_state_size());
}
