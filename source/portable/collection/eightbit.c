/* eightbit.c - see eightbit.h */
#include <string.h>
#include "../mastersystem/sound.h"
#include "../z80/z80_machine.h"
#include "eightbit.h"
#include "gba_memory.h"

#include "phantasy_star_1_codes.h"            /* made by build_portable.py: engine_codes[] and window_code[] */

extern const struct Z80Program phantasy_star_1_program, adventure_program, gaiden_program;       /* made by translate.py */

const struct EightBitGame eightbit_games[EIGHTBIT_GAMES] = {
    { 0x02D3B80, 0x80000, 0, 1, 0x4000, 0x2000, &phantasy_star_1_program },
    { 0x0353B80, 0x20000, 1, 0, 0, 0, &adventure_program },
    { 0x1EF2D50, 0x80000, 1, 0, 0x6000, 0x1000, &gaiden_program },
};

/* ---- the menus in C: they name the memory of the GBA by address --------------------------------------------------------- */

void ps1_call(int number);                    /* ingame/ps1_menu.c */
u32 gaiden_call(int number);                  /* ingame/gaiden_menu.c */

static struct EightBitMachine *caller;        /* the machine whose menu runs now, or 0 */

enum {
    WORK_RAM = 0x02015ADC,                    /* of the Z80 */
    PAGE = 0x0203D100,
    SAVES = 0x0E000000
};

static int is_inside(u32 address, u32 start, u32 size)
{
    return address - start < size;
}

u8 *eightbit_memory(u32 address)
{
    if (!caller)
        return 0;
    if (is_inside(address, WORK_RAM, 0x2000))
        return caller->console.ram + (address - WORK_RAM);
    if (is_inside(address, PAGE, 0x1000))
        return caller->page + (address - PAGE);
    if (is_inside(address, SAVES, SAVE_SIZE))
        return caller->save + (address - SAVES);
    return 0;
}

/* The games write a number from 60h to 7Eh, a bank that does not exist, to call a menu.  Afterwards slot 2 shows
 *     in Phantasy Star I   the Z80 code of the window; 7Eh shows only that and calls nothing
 *     in Gaiden            the page of text that the menu has written */
static int is_call(int bank)
{
    return bank >= 0x60 && bank < 0x7F;
}

static void call_menu(struct EightBitMachine *m, int number)
{
    caller = m;
    if (m->number == GAIDEN)
        gaiden_call(number);
    else if (m->number == PHANTASY_STAR_1 && number != 0x7E)
        ps1_call(number);
    caller = 0;
}

void eightbit_look(void (*look)(void))
{
    caller = &eightbit;
    look();
    caller = 0;
}

/* ---- the machine ---------------------------------------------------------------------------------------------------------- */

/* On the GBA, some instructions of Phantasy Star I are codes for the 8-bit engine, which does the work of several instructions
 * at once, and its letters are lower, because the screen is.  Here the original instructions and letters come back. */
enum { LETTERS = 0x770C8, LETTERS_SIZE = 0x25D, ORIGINAL_LETTERS = 0x1270200,
       ALT_LETTERS = 0x76E3F, ALT_SIZE = 0x289, ALT_BACKUP = 0x1271000 };      /* see source/psi_screen/__init__.py */

static const uint8_t *image_of(enum EightBitNumber number)
{
    static uint8_t phantasy_star_1[0x80000];
    const struct EightBitGame *game = &eightbit_games[number];

    if (number != PHANTASY_STAR_1)
        return rom_at(game->place, game->size);
    memcpy(phantasy_star_1, rom_at(game->place, game->size), game->size);
    for (unsigned i = 0; i < sizeof engine_codes / sizeof *engine_codes; i++)
        phantasy_star_1[engine_codes[i].place] = engine_codes[i].original;
    memcpy(phantasy_star_1 + LETTERS, rom_at(ORIGINAL_LETTERS, LETTERS_SIZE), LETTERS_SIZE);
    /* The R26 GBA font is fitted to the smaller LCD. Restore the exact
     * existing original alternate tiles for the 192-line portable viewport.
     * Earlier collection ROMs do not carry this marker and need no restore. */
    const uint8_t *backup = rom_at(ALT_BACKUP, 8 + ALT_SIZE);
    if (!memcmp(backup, "PS1ALT01", 8))
        memcpy(phantasy_star_1 + ALT_LETTERS, backup + 8, ALT_SIZE);
    return phantasy_star_1;
}

/* The collection prepares the part of the save memory that Gaiden uses. */
static void prepare_saves(struct EightBitMachine *m)
{
    static const uint8_t mark[5] = { 'G', 'G', 'S', 'V', 1 };
    const struct EightBitGame *game = &eightbit_games[m->number];

    if (m->number == GAIDEN && memcmp(m->save + 0x7F10, mark, sizeof mark)) {
        /* Normalize only blank media, preserving saves with a lost marker. */
        uint8_t *area = m->save + game->saves;
        uint32_t i = 0;
        while (i < game->saves_size && !area[i])
            i++;
        if (i == game->saves_size)
            memset(area, 0xFF, game->saves_size);
        memcpy(m->save + 0x7F10, mark, sizeof mark);
    }
}

void machine_reset(struct EightBitMachine *m, enum EightBitNumber number, uint8_t *save)
{
    const struct EightBitGame *game = &eightbit_games[number];

    memset(m, 0, sizeof *m);
    m->number = number;
    m->save = save;
    sms_reset(&m->console, image_of(number), game->size);
    m->console.is_gamegear = game->is_gamegear;
    m->console.has_fm = game->has_fm;
    m->console.cartridge_ram = m->save + game->saves;
    m->console.cartridge_ram_size = game->saves_size;
    prepare_saves(m);
}

const uint8_t *machine_page(const struct EightBitMachine *m, int page)
{
    if ((page == 4 || page == 5) && is_call(m->console.bank[3]) && !(m->console.bank[0] & 8)) {
        if (m->number == GAIDEN)
            return m->page + (page - 4) * 0x2000;
        if (m->number == PHANTASY_STAR_1)
            return window_code + (page - 4) * 0x2000;
    }
    return sms_page(&m->console, page);
}

int machine_write(struct EightBitMachine *m, unsigned address, uint8_t value)
{
    if (address == 0xFFFF && is_call(value)) {
        m->console.ram[address & 0x1FFF] = value;
        if (m == &eightbit && m->number == GAIDEN)
            machine_gaiden_transfer(m, value, z80.de.both, z80.hl.both);
        call_menu(m, value);
    }
    return sms_write(&m->console, address, value);
}

void machine_set_buttons(struct EightBitMachine *m, unsigned buttons)
{
    static const struct {
        unsigned gba, console;
    } names[] = { { K_UP, SMS_UP }, { K_DOWN, SMS_DOWN }, { K_LEFT, SMS_LEFT }, { K_RIGHT, SMS_RIGHT },
                  { K_B, SMS_BUTTON_1 }, { K_A, SMS_BUTTON_2 } };

    gba_buttons = buttons;
    m->console.buttons = 0xFF;
    for (unsigned i = 0; i < sizeof names / sizeof *names; i++)
        if (buttons & names[i].gba)
            m->console.buttons &= ~names[i].console;
    m->console.start = (buttons & K_START) != 0;
}

/* ---- the machine for the translated programs ----------------------------------------------------------------------------- */

struct EightBitMachine eightbit;
static struct SmsSound chips;
static int sound_line;                        /* the line up to which the sound of this frame was computed */

static void map_memory(void)
{
    enum { WORK_RAM_PAGE = 6 };               /* the next page is the same memory, but its last bytes choose the banks */

    for (int i = 0; i < 8; i++)
        z80_page[i] = machine_page(&eightbit, i);
    z80_page_to_write[WORK_RAM_PAGE] = eightbit.console.ram;
}

static u8 no_memory(u16 address)
{
    (void)address;
    return 0xFF;
}

static void write(u16 address, u8 value)
{
    if (machine_write(&eightbit, address, value))
        map_memory();
}

static u32 bank(u32 slot)
{
    return eightbit.console.bank[slot + 1];
}

static int interrupt_wanted(void)
{
    return sms_interrupt(&eightbit.console);
}

static u8 in(u8 port)
{
    return sms_in(&eightbit.console, port);
}

/* Computes the sound up to the line that is running. */
static void catch_up_sound(void)
{
    sms_sound_run(&chips, (eightbit.console.line - sound_line) * SMS_CYCLES);
    sound_line = eightbit.console.line;
}

static void out(u8 port, u8 value)
{
    if (sms_is_sound_port(&eightbit.console, port)) {
        catch_up_sound();
        sms_sound_out(&chips, port, value);
    }
    sms_out(&eightbit.console, port, value);
}

void eightbit_start(int number)
{
    static const struct Z80Machine machine = { no_memory, write, in, out, interrupt_wanted, bank };

    machine_reset(&eightbit, number, save_memory);
    sms_sound_reset(&chips, SAMPLES_PER_SECOND);
    z80_reset(eightbit_games[number].program, &machine);
    memset(z80_page_to_write, 0, sizeof z80_page_to_write);
    map_memory();
}

int eightbit_run_frame(unsigned buttons, uint32_t *picture, int16_t *sound)
{
    struct MasterSystem *console = &eightbit.console;
    int width = console->is_gamegear ? GG_WIDTH : SMS_WIDTH, height = console->is_gamegear ? GG_HEIGHT : SMS_HEIGHT;
    int top = console->is_gamegear ? GG_TOP : 0;

    machine_set_buttons(&eightbit, buttons);
    loudspeaker_begin(&chips.loudspeaker, sound);
    sound_line = 0;
    for (console->line = 0; console->line < SMS_LINES; console->line++) {
        int y = console->line - top;
        if (y >= 0 && y < height)
            sms_draw_line(console, y, picture + width * y);
        sms_begin_line(console);
        z80_run(SMS_CYCLES);
    }
    catch_up_sound();
    console->frame++;
    return chips.loudspeaker.count;
}

int eightbit_visit_state(Visit *visit)
{
    visit(&eightbit, offsetof(struct EightBitMachine, console.rom));       /* no addresses: they are different next time */
    visit(eightbit.page, sizeof eightbit.page);
    size_t at = offsetof(struct SmsSound, loudspeaker.out);
    uint8_t unused[sizeof chips.loudspeaker.out] = {0};
    visit(&chips, at);
    visit(unused, sizeof unused);
    visit((uint8_t *)&chips + at + sizeof unused, sizeof chips - at - sizeof unused);
    visit(&z80, sizeof z80);
    visit(&z80_left, sizeof z80_left);
    return 1;
}

void eightbit_state_restored(void)
{
    chips.loudspeaker.out = NULL;
    map_memory();
}
