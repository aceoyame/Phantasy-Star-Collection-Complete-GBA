/* scene.c - scenes of their own for Phantasy Star II: time, sound and text.  See scene.h. */
#include "ui.h"
#include "scene.h"
#include "ps2.h"
#include "ps2_portraits.h"

int sc_companions[2];

/* ---- time and sound ---- */

void sc_wait(int frames)
{
    while (frames-- > 0)
        hw_frame();
}

void sc_song(int number)
{
    G8(0xD204) = number;
}

/* ---- the pictures ---- */

const struct ArtEntry *sc_find_art(int slot)
{
    static const char magic[8] = "PSCART1";
    const struct {
        char magic[8];
        u32 slots;
        struct ArtEntry entries[ART_SLOTS];
    } *table = (void *)MEM(0x08B90960);

    for (int i = 0; i < 8; i++)
        if (table->magic[i] != magic[i])
            return 0;
    return slot >= 0 && slot < ART_SLOTS && (u32)slot < table->slots && table->entries[slot].tile_count ? &table->entries[slot] : 0;
}

int sc_art(int slot)
{
    return sc_find_art(slot) != 0;
}

/* ---- the game's portraits ---- */

const struct Portrait *sc_find_portrait(int who)
{
    for (unsigned i = 0; i < sizeof portraits / sizeof *portraits; i++)
        if (portraits[i].id == who)
            return &portraits[i];
    return 0;
}

/* Unpacks one tile: a list of values with the places they go to, then the values that are left.  Returns the next address, 0
 * at the end of the portrait. */
u32 sc_unpack_portrait_tile(u32 address, u8 bytes[32])
{
    u32 done = 0;
    int count = P2ROM(address++);

    if (count == 0xFF)
        return 0;
    while (count--) {
        int value = P2ROM(address);
        u32 places = (u32)P2ROM(address + 1) << 24 | (u32)P2ROM(address + 2) << 16 | (u32)P2ROM(address + 3) << 8 |
                     P2ROM(address + 4);
        address += 5;
        for (int i = 0; i < 32; i++)
            if (places >> (31 - i) & 1)
                bytes[i] = value;
        done |= places;
    }
    for (int i = 0; i < 32; i++)
        if (!(done >> (31 - i) & 1))
            bytes[i] = P2ROM(address++);
    return address;
}

/* ---- text ---- */

enum { TEXT_COLUMN = 2, TEXT_ROW = 15, TEXT_WIDTH = 26, TEXT_ROWS = 4 };

void sc_quiet(void)
{
    sc_clear(0, 14, 30, 6);
}

/* Waits for a new press of a button; the cursor blinks.  ready = the buttons have been released since the text began. */
static void wait_for_player(int ready)
{
    for (int frame = 0;; frame++) {
        hw_frame();
        ui_cursor(26, 18, frame >> 4 & 1);
        if (!(hw_keys() & K_CLOSE))
            ready = 1;
        else if (ready)
            break;
    }
    ui_beep(0);
    while (hw_keys() & K_CLOSE)
        hw_frame();
}

/* the text that a letter of sc_say() stands for: itself or a name */
static void expand_letter(int letter, char text[8])
{
    if (letter < 8 || letter == 0x10) {
        p2_member(letter & 7, text);
    } else if (letter == 0x0E || letter == 0x0F) {
        p2_member(sc_companions[letter - 0x0E], text);
    } else {
        text[0] = letter;
        text[1] = 0;
    }
}

void sc_say(const char *text)
{
    int x = 0, y = 0, ready = 0;

    ui_window(1, 14, 28, 6);
    for (;;) {
        int letter = (u8)*text++;
        if (!letter || letter == '\f') {
            wait_for_player(ready);
            if (!letter)
                return;
            ui_clear(TEXT_COLUMN, TEXT_ROW, TEXT_WIDTH, TEXT_ROWS);
            x = y = ready = 0;
            continue;
        }
        if (letter == '\n') {
            x = 0;
            y++;
            continue;
        }

        char expanded[8];
        expand_letter(letter, expanded);
        for (const char *next = expanded; *next; next++) {
            char one[2] = { *next, 0 };
            ui_text(TEXT_COLUMN + x++, TEXT_ROW + y, one);
            int hurry = ready && (hw_keys() & (K_A | K_B));
            if (!hurry)
                sc_wait(2);
            if (!hw_keys())
                ready = 1;
        }
    }
}
