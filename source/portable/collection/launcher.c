/* launcher.c - the pages before a game begins: the title, the main games, and MORE GAMES; and the window PAUSE in a game.  They work and look
 * like those of the GBA version.  launcher_pictures.py makes the pictures; a game that cannot be played here, because its cartridge image is
 * missing, says so in a window over them.  Only a build with --simple-launcher draws plain lists. */
#include <string.h>
#include "game.h"
#include "gba_memory.h"
#include "launcher_pictures.h"

enum { WIDTH = LAUNCHER_WIDTH, HEIGHT = LAUNCHER_HEIGHT, LETTER = 6, FIRST_ROW = 38, ROW = 10, MOST_ROWS = 10 };
enum { NIGHT = 0x200804, FRAME = 0xF0A048, TEXT = 0xF0F0F0, CHOSEN = 0x40F0F8, TITLE = 0x30C0E8, DIM = 0x806860 };         /* 0xBBGGRR */

enum Page { TITLE_PAGE, FIRST_PAGE, MORE_GAMES };

static enum Page page;
static int chosen;                            /* row */
static unsigned buttons_before;

/* ---- drawing ------------------------------------------------------------------------------------------------------------------ */

static const uint8_t font[][7] = {            /* A to Z, five pixels wide */
    { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 }, { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E }, { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E },
    { 0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E }, { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F }, { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 },
    { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F }, { 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 }, { 0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E },
    { 0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C }, { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 }, { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F },
    { 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11 }, { 0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11 }, { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E },
    { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 }, { 0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D }, { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 },
    { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E }, { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 }, { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E },
    { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04 }, { 0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A }, { 0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11 },
    { 0x11, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04 }, { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F },
};

static int width = WIDTH;                     /* of the picture that is being drawn */

static void draw_text(uint32_t *picture, int x, int y, const char *text, uint32_t colour)
{
    for (; *text; text++, x += LETTER) {
        if (*text < 'A' || *text > 'Z')
            continue;
        const uint8_t *letter = font[*text - 'A'];
        for (int row = 0; row < 7; row++)
            for (int column = 0; column < 5; column++)
                if (letter[row] >> (4 - column) & 1)
                    picture[(y + row) * width + x + column] = colour;
    }
}

static void draw_centred(uint32_t *picture, int y, const char *text, uint32_t colour)
{
    draw_text(picture, (WIDTH - LETTER * (int)strlen(text)) / 2, y, text, colour);
}

/* ---- the lists -------------------------------------------------------------------------------------------------------------------- */

/* Collects the games of the page that is shown.  Row 4 of the first page is MORE GAMES: 0. */
static int rows_of_page(const struct Game **rows)
{
    int count = 0;

    for (const struct Game *game = games; game->title; game++)
        if (game->on_first_page == (page == FIRST_PAGE))
            rows[count++] = game;
    if (page == FIRST_PAGE)
        rows[count++] = 0;
    return count;
}

#if !HAS_LAUNCHER_PICTURES
static void draw_frame(uint32_t *picture, int left, int top, int right, int bottom)
{
    for (int x = left; x <= right; x++)
        picture[top * WIDTH + x] = picture[bottom * WIDTH + x] = FRAME;
    for (int y = top; y <= bottom; y++)
        picture[y * WIDTH + left] = picture[y * WIDTH + right] = FRAME;
}

static void draw_list(uint32_t *picture, const struct Game **rows, int count)
{
    draw_centred(picture, 14, page == FIRST_PAGE ? "PHANTASY STAR COLLECTION" : "MORE GAMES", TITLE);
    draw_frame(picture, 12, FIRST_ROW - 8, WIDTH - 13, FIRST_ROW + ROW * count + 4);
    for (int i = 0; i < count; i++) {
        int can_be_played = !rows[i] || rows[i]->start;
        draw_centred(picture, FIRST_ROW + ROW * i, rows[i] ? rows[i]->title : "MORE GAMES",
                     i == chosen ? CHOSEN : can_be_played ? TEXT : DIM);
    }
    if (rows[chosen])
        draw_centred(picture, HEIGHT - 10, rows[chosen]->start ? rows[chosen]->machine : "ITS CARTRIDGE IMAGE IS MISSING", FRAME);
}

#endif

#if HAS_LAUNCHER_PICTURES
static void draw_picture(uint32_t *picture, int number)
{
    const uint8_t *packed = launcher_pictures[number].packed;

    for (int dots = 0; dots < WIDTH * HEIGHT; packed += 2)
        for (int i = 0; i < packed[0]; i++)
            picture[dots++] = launcher_pictures[number].colours[packed[1]];
}

static unsigned title_time;

static void draw_missing(uint32_t *picture);
#endif

void launcher_start(void)
{
    page = TITLE_PAGE;
    chosen = 0;
    buttons_before = ~0u;
}

const struct Game *launcher_run_frame(unsigned buttons, uint32_t *picture)
{
    const struct Game *rows[MOST_ROWS];
    unsigned pressed = buttons & ~buttons_before;
    int count = rows_of_page(rows);

    buttons_before = buttons;
    width = WIDTH;
    for (int i = 0; i < WIDTH * HEIGHT; i++)
        picture[i] = NIGHT;
    if (page == TITLE_PAGE) {
        draw_centred(picture, 60, "PHANTASY STAR COLLECTION", TITLE);
        draw_centred(picture, 100, "PRESS START", TEXT);
#if HAS_LAUNCHER_PICTURES
        draw_picture(picture, title_time++ / 32 & 1 ? PICTURE_TITLE : PICTURE_PRESS_START);
#endif
        if (pressed & (K_START | K_A))
            page = FIRST_PAGE;
        return 0;
    }
#if HAS_LAUNCHER_PICTURES
    draw_picture(picture, (page == FIRST_PAGE ? PICTURE_FIRST_PAGE : PICTURE_MORE_GAMES) + chosen);
    if (rows[chosen] && !rows[chosen]->start)
        draw_missing(picture);
#else
    draw_list(picture, rows, count);
#endif
    if (pressed & K_DOWN)
        chosen = (chosen + 1) % count;
    else if (pressed & K_UP)
        chosen = (chosen + count - 1) % count;
    else if ((pressed & K_B) && page == MORE_GAMES) {
        page = FIRST_PAGE;
        chosen = rows_of_page(rows) - 1;
    } else if (pressed & (K_A | K_START)) {
        if (rows[chosen])
            return rows[chosen]->start ? rows[chosen] : 0;
        page = MORE_GAMES;
        chosen = 0;
    }
    return 0;
}

/* ---- PAUSE: CONTINUE and QUIT ------------------------------------------------------------------------------------------------------ */

enum { BLUE = 0xE09030, DARK_BLUE = 0x904810, LIGHT = 0xF0F0F0, SHADOW = 0x404040, RED = 0x2020E0, BLACK = 0x101010 };

static void draw_box(uint32_t *picture, int left, int top, int right, int bottom, uint32_t inside, uint32_t edge)
{
    for (int y = top; y <= bottom; y++)
        for (int x = left; x <= right; x++)
            picture[y * width + x] = y == top || y == bottom || x == left || x == right ? edge : inside;
}

#if HAS_LAUNCHER_PICTURES
static void draw_missing(uint32_t *picture)
{
    static const char text[] = "CARTRIDGE IMAGE MISSING";
    int left = (WIDTH - LETTER * (int)(sizeof text - 1)) / 2 - 8, top = HEIGHT - 22;

    draw_box(picture, left + 1, top + 1, WIDTH - left + 1, top + 17, SHADOW, SHADOW);
    draw_box(picture, left, top, WIDTH - left, top + 16, BLUE, LIGHT);
    draw_text(picture, left + 9, top + 5, text, LIGHT);
}
#endif

void pause_draw(uint32_t *picture, int picture_width, int picture_height, int quit_is_chosen)
{
    static const char *const rows[] = { "CONTINUE", "QUIT" };
    int left = picture_width / 2 - 36, top = picture_height / 2 - 20;

    width = picture_width;
    draw_box(picture, left, top, left + 37, top + 12, BLUE, LIGHT);
    draw_text(picture, left + 5, top + 3, "PAUSE", LIGHT);
    draw_box(picture, left + 1, top + 13, left + 74, top + 41, SHADOW, SHADOW);
    draw_box(picture, left, top + 12, left + 73, top + 40, BLUE, LIGHT);
    for (int row = 0; row < 2; row++) {
        int y = top + 16 + 12 * row;
        draw_box(picture, left + 4, y, left + 17, y + 8, row == quit_is_chosen ? RED : BLACK, LIGHT);
        draw_text(picture, left + 21, y + 1, rows[row], row == quit_is_chosen ? LIGHT : DARK_BLUE);
    }
}
