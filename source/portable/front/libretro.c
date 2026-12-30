/* libretro.c - Phantasy Star Collection as a "core" for RetroArch and all other programs with the interface libretro.
 *
 * libretro (libretro.com) is an agreement between games and the programs that show them, on Windows, Android, iOS and many
 * consoles: the core computes pictures and sound, the program around it does the rest.  The file that one opens is the ROM of the
 * collection; RESET goes back to the lists.  The tests of the project use the same interface, see tests/psc/console.py. */
#include "../megadrive/megadrive.h"
#include <stdbool.h>
#include <string.h>
#include "adventures.h"
#include "collection.h"
#include "../collection/eightbit.h"
#include "gba_memory.h"
#include "megadrive_games.h"
#include "../m68000/m68k.h"

/* ---- the parts of the interface that are used here --------------------------------------------------------------------------- */

#ifdef _WIN32
#define EXPORT __declspec(dllexport)
#else
#define EXPORT __attribute__((visibility("default")))
#endif

struct retro_game_info {
    const char *path;
    const void *data;
    size_t size;
    const char *meta;
};

struct retro_system_info {
    const char *library_name, *library_version, *valid_extensions;
    bool need_fullpath, block_extract;
};

struct retro_game_geometry {
    unsigned base_width, base_height, max_width, max_height;
    float aspect_ratio;                       /* 0: square pixels */
};

struct retro_system_av_info {
    struct retro_game_geometry geometry;
    struct {
        double fps, sample_rate;
    } timing;
};

struct retro_memory_descriptor {
    uint64_t flags;
    void *ptr;
    size_t offset, start, select, disconnect, len;
    const char *addrspace;
};

struct retro_memory_map {
    const struct retro_memory_descriptor *descriptors;
    unsigned num_descriptors;
};

enum { API_VERSION = 1, JOYPAD = 1, REGION_NTSC = 0, SAVE_RAM = 0, XRGB8888 = 1 };
enum { SET_PIXEL_FORMAT = 10, SET_GEOMETRY = 37, SET_MEMORY_MAPS = 36 | 0x10000 };

static bool (*environment)(unsigned command, void *data);
static void (*show_picture)(const void *data, unsigned width, unsigned height, size_t bytes_per_row);
static size_t (*play_sound)(const int16_t *samples, size_t count);
static void (*poll_buttons)(void);
static int16_t (*button_state)(unsigned port, unsigned device, unsigned index, unsigned id);

EXPORT void retro_set_environment(bool (*function)(unsigned, void *)) { environment = function; }
EXPORT void retro_set_video_refresh(void (*function)(const void *, unsigned, unsigned, size_t)) { show_picture = function; }
EXPORT void retro_set_audio_sample_batch(size_t (*function)(const int16_t *, size_t)) { play_sound = function; }
EXPORT void retro_set_audio_sample(void (*function)(int16_t, int16_t)) { (void)function; }
EXPORT void retro_set_input_poll(void (*function)(void)) { poll_buttons = function; }
EXPORT void retro_set_input_state(int16_t (*function)(unsigned, unsigned, unsigned, unsigned)) { button_state = function; }

/* ---- what this core is --------------------------------------------------------------------------------------------------------- */

EXPORT unsigned retro_api_version(void) { return API_VERSION; }
EXPORT unsigned retro_get_region(void) { return REGION_NTSC; }
EXPORT void retro_init(void) {}
EXPORT void retro_deinit(void) {}
EXPORT void retro_set_controller_port_device(unsigned port, unsigned device) { (void)port, (void)device; }
EXPORT void retro_cheat_reset(void) {}
EXPORT void retro_cheat_set(unsigned index, bool enabled, const char *code) { (void)index, (void)enabled, (void)code; }

EXPORT void retro_get_system_info(struct retro_system_info *info)
{
    memset(info, 0, sizeof *info);
    info->library_name = "Phantasy Star Collection";
    info->library_version = "0608";
    info->valid_extensions = "gba";
}

EXPORT void retro_get_system_av_info(struct retro_system_av_info *info)
{
    memset(info, 0, sizeof *info);
    info->geometry = (struct retro_game_geometry){ MOST_WIDTH, MOST_HEIGHT, MOST_WIDTH, MOST_HEIGHT, 0 };
    info->timing.fps = FRAMES_PER_SECOND;
    info->timing.sample_rate = SAMPLES_PER_SECOND;
}

/* ---- the game ---------------------------------------------------------------------------------------------------------------------- */

static uint8_t rom[COLLECTION_SIZE];

/* The memory under its GBA addresses, for tests and for the cheat search of the program around us. */
static void show_memory(void)
{
    struct retro_memory_descriptor memory[] = {
        { .ptr = save_memory, .start = 0x0E000000, .len = GBA_SAVE_SIZE },
        { .ptr = m68k_ram, .start = 0x02000288, .len = sizeof m68k_ram },
        { .ptr = eightbit.console.ram, .start = 0x02015ADC, .len = sizeof eightbit.console.ram },
        { .ptr = gba_memory(MENU_MEMORY), .start = MENU_MEMORY, .len = MENU_MEMORY_SIZE },
        { .ptr = cartridge, .start = 0x10000000, .len = sizeof cartridge },          /* not an address of the GBA */
        { .ptr = md.vdp.colours, .start = 0x11000000, .len = sizeof md.vdp.colours },  /* nor this: the Mega Drive's colours */
    };
    struct retro_memory_map map = { memory, sizeof memory / sizeof *memory };

    environment(SET_MEMORY_MAPS, &map);
}

EXPORT bool retro_load_game(const struct retro_game_info *game)
{
    int format = XRGB8888;

    if (!game || !environment || !collection_rom_layout_ok(game->data, game->size) ||
        !environment(SET_PIXEL_FORMAT, &format))
        return false;
    memcpy(rom, game->data, COLLECTION_SIZE);
    memset(save_memory, 0xFF, SAVE_SIZE);     /* the program around us puts the save file here before the first frame */
    show_memory();
    collection_start(rom);
    return true;
}

EXPORT bool retro_load_game_special(unsigned type, const struct retro_game_info *info, size_t count)
{
    (void)type, (void)info, (void)count;
    return false;
}

EXPORT void retro_unload_game(void) { collection_end(); }
EXPORT void retro_reset(void) { collection_leave_game(); }
EXPORT void *retro_get_memory_data(unsigned id) { return id == SAVE_RAM ? save_memory : 0; }
EXPORT size_t retro_get_memory_size(unsigned id) { return id == SAVE_RAM ? SAVE_SIZE : 0; }

static unsigned held_buttons(void)
{
    /* the interface numbers them: B Y select start up down left right A X L R */
    static const unsigned names[12] = { K_B, 0, K_SELECT, K_START, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_A, 0, K_L, K_R };
    unsigned buttons = 0;

    poll_buttons();
    for (unsigned id = 0; id < 12; id++)
        if (button_state(0, JOYPAD, 0, id))
            buttons |= names[id];
    return buttons;
}

static void set_size(int width, int height)
{
    static int old_width, old_height;
    struct retro_game_geometry geometry = { width, height, MOST_WIDTH, MOST_HEIGHT, 0 };

    if (width != old_width || height != old_height)
        environment(SET_GEOMETRY, &geometry);
    old_width = width, old_height = height;
}

EXPORT void retro_run(void)
{
    static uint32_t picture[MOST_PIXELS];
    static int16_t sound[2 * MOST_SAMPLES];
    struct Frame frame = collection_run_frame(held_buttons(), picture, sound);

    for (int i = 0; i < frame.width * frame.height; i++)          /* 0xBBGGRR to 0xRRGGBB */
        picture[i] = (picture[i] & 0xFF) << 16 | (picture[i] & 0xFF00) | picture[i] >> 16;
    set_size(frame.width, frame.height);
    show_picture(picture, frame.width, frame.height, frame.width * sizeof *picture);
    play_sound(sound, frame.samples);
}

EXPORT size_t retro_serialize_size(void) { return collection_state_size(); }
EXPORT bool retro_serialize(void *data, size_t size) { return collection_store_state_checked(data, size); }
EXPORT bool retro_unserialize(const void *data, size_t size) { return collection_restore_state_checked(data, size); }
