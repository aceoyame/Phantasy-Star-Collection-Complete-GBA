/* adventures.c - see adventures.h */
#include <string.h>
#include "../megadrive/megadrive.h"
#include "adventures.h"
#include "megadrive_games.h"                  /* megadrive_buttons() */
#include "save_menu.h"                        /* source/adventures */
#include "nei_pieces.h"                       /* made by build_portable.py */

/* Only selected programs are declared and referenced. */
#if PSC_TA_MASK & (1u << 0)
extern const struct M68kProgram anne_program;
#endif
#if PSC_TA_MASK & (1u << 1)
extern const struct M68kProgram rudger_program;
#endif
#if PSC_TA_MASK & (1u << 2)
extern const struct M68kProgram kinds_program;
#endif
#if PSC_TA_MASK & (1u << 3)
extern const struct M68kProgram shilka_program;
#endif
#if PSC_TA_MASK & (1u << 4)
extern const struct M68kProgram amia_program;
#endif
#if PSC_TA_MASK & (1u << 5)
extern const struct M68kProgram huey_program;
#endif
#if PSC_TA_MASK & (1u << 6)
extern const struct M68kProgram eusis_program;
#endif
#if PSC_TA_MASK & (1u << 7)
extern const struct M68kProgram nei_program;
#endif

const struct M68kProgram *const adventure_programs[ADVENTURES] = {
#if PSC_TA_MASK & (1u << 0)
    [0] = &anne_program,
#else
    [0] = 0,
#endif
#if PSC_TA_MASK & (1u << 1)
    [1] = &rudger_program,
#else
    [1] = 0,
#endif
#if PSC_TA_MASK & (1u << 2)
    [2] = &kinds_program,
#else
    [2] = 0,
#endif
#if PSC_TA_MASK & (1u << 3)
    [3] = &shilka_program,
#else
    [3] = 0,
#endif
#if PSC_TA_MASK & (1u << 4)
    [4] = &amia_program,
#else
    [4] = 0,
#endif
#if PSC_TA_MASK & (1u << 5)
    [5] = &huey_program,
#else
    [5] = 0,
#endif
#if PSC_TA_MASK & (1u << 6)
    [6] = &eusis_program,
#else
    [6] = 0,
#endif
#if PSC_TA_MASK & (1u << 7)
    [7] = &nei_program,
#else
    [7] = 0,
#endif
};

/* The English translation adds up the whole image and stops with a red picture if the sum is wrong.  It is, because the collection
 * has left out unused parts.  BEQ becomes BRA: the sum is always right.  programs.py does the same for the translated program. */
static void leave_out_sum_test(uint16_t *words)
{
    static const uint16_t test[] = { 0x671E, 0x23FC, 0xC000, 0x0000, 0x00C0, 0x0004, 0x723F, 0x33FC, 0x000E };

    for (int i = 0; i + (int)(sizeof test / sizeof *test) <= ADVENTURE_SIZE / 2; i++)
        if (!memcmp(words + i, test, sizeof test))
            words[i] = 0x601E;
}

enum { GBA_ROM = ADVENTURE_ROM_BASE, PIECE = ADVENTURE_PIECE_SIZE };

static void copy_piece(uint16_t *words, int number, const uint8_t *bytes)
{
    words += number * (PIECE / 2);
    for (int i = 0; i < PIECE / 2; i++)
        words[i] = bytes[2 * i] << 8 | bytes[2 * i + 1];
}

static const uint8_t *at_address(uint32_t gba_address)
{
    return rom_at(gba_address - GBA_ROM, PIECE);
}

static uint32_t long_at(uint32_t gba_address)
{
    const uint8_t *p = at_address(gba_address);

    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

/* The collection keeps a list of its additional games: address of the title, of the image, size, kind.  The image of an adventure
 * is a list of addresses of 64 pieces of 4 KB, because the eight games have much in common; bit 0 is a mark. */
void adventure_image(enum AdventureNumber number, uint16_t *words)
{
    enum { LIST = ADVENTURE_ROM_BASE + ADVENTURE_DIR_OFFSET, ENTRY = ADVENTURE_DIR_ENTRY };
    if ((unsigned)number >= ADVENTURES || !adventure_programs[number])
        return;
    uint32_t pieces = long_at(LIST + ENTRY * number + 4);

    for (int i = 0; i < ADVENTURE_SIZE / PIECE; i++)
        copy_piece(words, i, at_address(long_at(pieces + 4 * i) & ~1u));
    if (number == NEI)                        /* some of hers are not in the collection, see programs.py */
        for (unsigned i = 0; i < sizeof nei_pieces / sizeof *nei_pieces; i++)
            copy_piece(words, nei_pieces[i].number, nei_pieces[i].bytes);
    leave_out_sum_test(words);
}

/* ---- saves ------------------------------------------------------------------------------------------------------------------- */

/* The save menu is that of the GBA version (source/adventures/save_menu.c); this is what it needs besides save_machine_portable.h. */
int running_game;
struct State save_state;
u8 save_buffer[256];
char room_name[32], short_info[32];

static struct Window window;
static u8 window_pixels[WINDOW_HEIGHT][WINDOW_WIDTH];     /* BACK to DIM */

void save_copy(void *to, const void *from, u32 count)
{
    memcpy(to, from, count);
}

void clear_window(void)
{
    memset(window_pixels, BACK, sizeof window_pixels);
}

void set_pixel(u32 x, u32 y, u32 colour)
{
    window_pixels[y][x] = colour;
}

void open_window(u32 game, u32 at_the_start)
{
    window_begin(&window, game, at_the_start);
}

static void draw_window(uint32_t *picture)
{
    enum { LEFT = (MD_MOST_COLUMNS - WINDOW_WIDTH) / 2, TOP = (MD_VISIBLE_LINES - WINDOW_HEIGHT) / 2 };
    static const uint32_t colours[] = { 0, 0x500808, 0xF8A858, 0xF8F8F8, 0x40F0F8, 0xB8B880 };         /* 0xBBGGRR */

    for (int y = 0; y < WINDOW_HEIGHT; y++)
        for (int x = 0; x < WINDOW_WIDTH; x++)
            picture[(TOP + y) * MD_MOST_COLUMNS + LEFT + x] = colours[window_pixels[y][x]];
}

/* The games keep 128 bytes themselves, in a chip on their cartridge.  The collection has a place for each of the eight chips. */
enum { CHIPS = 0x7000, CHIPS_MARK = 0x7F00 };
#if PSC_TA_MASK
static const uint8_t chips_mark[5] = { 'M', 'D', 'E', 'E', 1 };
#endif

static uint8_t *place_of_chip(void)
{
    return save_memory + CHIPS + running_game * sizeof md.eeprom.data;
}

#if PSC_TA_MASK
static void read_chip(void)
{
    if (memcmp(save_memory + CHIPS_MARK, chips_mark, sizeof chips_mark)) {
        memset(save_memory + CHIPS, 0xFF, ADVENTURES * sizeof md.eeprom.data);
        memcpy(save_memory + CHIPS_MARK, chips_mark, sizeof chips_mark);
    }
    memcpy(md.eeprom.data, place_of_chip(), sizeof md.eeprom.data);
}

#endif

/* ---- running --------------------------------------------------------------------------------------------------------------- */

void adventure_start(int number)
{
#if PSC_TA_MASK
    static uint16_t image[ADVENTURE_SIZE / 2];
    if (number < 0 || number >= ADVENTURES || !adventure_programs[number])
        return;

    adventure_image(number, image);
    md_reset(image, ADVENTURE_SIZE, adventure_programs[number], &adventure_driver_program);
    running_game = number;
    memset(&save_state, 0, sizeof save_state);
    window.page = CLOSED;
    read_chip();
#else
    (void)number;
#endif
}

int adventure_run_frame(unsigned buttons, uint32_t *picture, int16_t *sound)
{
    if (window.page != CLOSED)
        window_step(&window, buttons);
    else
        buttons = menu_input(buttons);        /* this may open the window */
    if (window.page == CLOSED) {
        md_draws = picture_is_wanted;
        int samples = md_run_frame(megadrive_buttons(buttons, THREE_BUTTONS), picture, sound);
        memcpy(place_of_chip(), md.eeprom.data, sizeof md.eeprom.data);
        return samples;
    }
    int samples = md_stand_still(picture, sound);
    draw_window(picture);
    return samples;
}

int adventure_visit_state(Visit *visit)
{
    visit(&save_state, sizeof save_state);
    md_visit_state(visit);
    return window.page == CLOSED;             /* the window knows its texts by their address, which is different next time */
}
