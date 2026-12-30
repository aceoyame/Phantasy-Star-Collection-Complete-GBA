/*
 * battle_zio.c - the fights against Zio: his colours, the great face that appears above him,
 * and the red lightning of BLACK WAVE (IV-17).
 *
 * In the original the fight begins with a white screen.  Zio's picture has two parts with colours of their own: the face, in the first
 * eight rows of its cells, and he himself.  The face is not there until he uses NIGHTMARE; then it comes out of the dark.  A gem on
 * his breast and the eyes of the face glow.  battle_enemies.c draws both parts in the two lines of colours that are set here.
 *
 * BLACK WAVE (skill 0x54) unpacks the original Nemesis lightning sheet (0x21F820, 105 tiles, reversed inside the GBA ROM) via
 * get_tiles() and alternates the two symmetric Genesis sprite frames (loc_3317C and loc_331DE) for 7 cycles of 6 frames after the
 * 10-frame delay (loc_34176), using the exact crimson/dark-red/black palette from loc_D392 (0x000A, 0x0004, 0x0000).
 * Pixels are blitted directly to Mode 4 VRAM using 16-bit halfword writes (safe on real GBA hardware) while leaving PAGE clean.
 */
#include "battle.h"

#define SCREEN_COLOURS ((volatile u16 *)0x05000000)
#define VRAM_BYTES ((volatile u16 *)0x06000000)
#define TILES ((u32 *)0x0203B000)                         /* shared unpack scratch buffer (battle_background.c) */
#define TILE_CODES ((u16 *)0x0203EC00)
#define ZIO_EVENT ((const volatile u8 *)0x0200D000)     /* the story: what the game shows just now, high byte first; at 17: how far */

enum {
    COLOURS_OF_BODY = 0x343CA,
    COLOURS_OF_FACE = 0x3400A,
    NUMBER_OF_COLOURS = 13,                             /* in the original, from colour 0 on */
    NIGHTMARE = 0x53,
    BLACK_WAVE = 0x54,
    FACE_APPEARS = 0x0910,
    FACE_IS_THERE = 52,
    WHOLE_FACE = 7,
    GEM = 8,
    FIRST_EYE = 12,
    BLACK_WAVE_ART = 0x21F820,                          /* PLC entry 0xEA: 105 Nemesis-compressed 4bpp tiles */
    BLACK_WAVE_TILES = 105,
    BLACK_WAVE_DELAY = 10,                              /* loc_34176 */
    BLACK_WAVE_CYCLES = 7,                              /* loc_33D7A: cmpi.b #7, $10(a4) */
    BLACK_WAVE_END = BLACK_WAVE_DELAY + BLACK_WAVE_CYCLES * 6,
    BW_RED = LINE_FACE + 14,                            /* unused palette slots in Zio fights */
    BW_DARK_RED = LINE_FACE + 15,
    BW_BLACK = LINE_ZIO + 15,
    BW_CENTER_X = 120,
    BW_TOP_Y = 0
};

struct WavePiece { signed char x, y; u8 w, h, tile; };

/* Left-half sprite pieces of loc_3317C (each is mirrored across BW_CENTER_X to form the full 16-sprite frame). */
static const struct WavePiece WAVE_FRAME_A[7] = {
    { -16,   0, 2, 4, 0x0C },
    {  -8,  32, 1, 4, 0x14 },
    { -16,  48, 1, 2, 0x18 },
    { -24,  64, 2, 4, 0x1A },
    { -24,  96, 2, 2, 0x22 },
    { -16, 112, 1, 1, 0x26 },
    { -32, 112, 2, 3, 0x27 },
};

/* Left-half sprite pieces of loc_331DE (each is mirrored across BW_CENTER_X to form the full 18-sprite frame). */
static const struct WavePiece WAVE_FRAME_B[8] = {
    { -24,  -8, 3, 4, 0x2D },
    { -24,  24, 3, 2, 0x39 },
    { -24,  40, 2, 3, 0x3F },
    { -32,  56, 1, 1, 0x45 },
    { -40,  64, 3, 3, 0x46 },
    { -48,  88, 3, 2, 0x4F },
    { -48, 104, 3, 4, 0x55 },
    { -64, 104, 2, 4, 0x61 },
};

int is_zio(u32 kind) { return kind == ZIO || kind == ZIO_AGAIN || kind == ZIO_IN_THE_STORY; }

int zios_face_is_there(void) { return FIGHT->face; }

/* The game tells us about each action of an enemy. */
void zio_acts(u32 kind, u32 skill)
{
    if (!is_zio(kind))
        return;
    if ((skill == NIGHTMARE || skill == BLACK_WAVE) && !FIGHT->face)
        FIGHT->face = 1;
    if (skill == BLACK_WAVE)
        FIGHT->black_wave = 1;
}

static int appears_in_the_story(void)
{
    return ZIO_SCENE && ZIO_STATE >= 4 && !((ZIO_EVENT[0] << 8 | ZIO_EVENT[1]) == FACE_APPEARS && ZIO_EVENT[17] <= FACE_IS_THERE);
}

static void set_colour(u32 number, u32 colour)
{
    PALETTE[number] = SCREEN_COLOURS[number] = gba_colour(colour);
}

/* At most so bright: 0 to 7. */
static u32 at_most(u32 colour, u32 brightness)
{
    for (u32 part = 0; part < 12; part += 4)
        if ((colour >> part & 15) > 2 * brightness)
            colour = (colour & ~(15 << part)) | 2 * brightness << part;
    return colour;
}

void zio_colours(void)
{
    for (u32 i = 1; i <= NUMBER_OF_COLOURS; i++) {
        set_colour(LINE_ZIO + i, at_least(half_at(COLOURS_OF_BODY + 2 * i), FIGHT->white));
        set_colour(LINE_FACE + i, at_most(half_at(COLOURS_OF_FACE + 2 * i), FIGHT->face));
    }
}

static u8 map_wave_pixel(u32 index)
{
    if (index == 10)
        return BW_RED;
    if (index == 11)
        return BW_DARK_RED;
    if (index == 13)
        return BW_BLACK;
    return 0;
}

static void put_vram_dot(int x, int y, u8 colour)
{
    if ((u32)x >= SCREEN_W || (u32)y >= PARTY_END)
        return;
    volatile u16 *cell = &VRAM_BYTES[(y * SCREEN_W + x) >> 1];
    u16 pair = *cell;
    if (x & 1)
        pair = (u16)((pair & 0x00FFu) | ((u16)colour << 8));
    else
        pair = (u16)((pair & 0xFF00u) | colour);
    *cell = pair;
}

static void draw_wave_piece(const struct WavePiece *p, int mirror)
{
    int base_x = mirror ? BW_CENTER_X - p->x - p->w * 8 : BW_CENTER_X + p->x;
    int base_y = BW_TOP_Y + p->y;

    for (u32 tx = 0; tx < p->w; tx++) {
        for (u32 ty = 0; ty < p->h; ty++) {
            u32 tile_index = p->tile + tx * p->h + ty;   /* Genesis sprite tiles are column-major */
            if (tile_index >= BLACK_WAVE_TILES)
                continue;
            const u32 *rows = &TILES[tile_index * 8];
            int dx0 = base_x + (int)(mirror ? (p->w - 1 - tx) : tx) * 8;
            int dy0 = base_y + (int)ty * 8;
            for (u32 py = 0; py < 8; py++) {
                u32 row = rows[py];
                for (u32 px = 0; px < 8; px++) {
                    u32 sx = mirror ? 7 - px : px;
                    u8 colour = map_wave_pixel((row >> (sx * 4)) & 15);
                    if (colour)
                        put_vram_dot(dx0 + (int)px, dy0 + (int)py, colour);
                }
            }
        }
    }
}

/* Restore the central lightning area of Mode 4 VRAM from the clean software PAGE buffer. */
static void restore_wave_area(void)
{
    enum { X0 = 56, X1 = 184 };
    for (u32 y = 0; y < PARTY_END; y++) {
        const u16 *src = (const u16 *)(PAGE + y * SCREEN_W + X0);
        volatile u16 *dst = VRAM_BYTES + (y * SCREEN_W + X0) / 2;
        for (u32 i = 0; i < (X1 - X0) / 2; i++)
            dst[i] = src[i];
    }
}

static void step_black_wave(void)
{
    u32 frame = FIGHT->black_wave;
    if (!frame)
        return;
    u32 t = frame - 1;
    if (t == 0) {
        get_tiles(BLACK_WAVE_ART, BLACK_WAVE_TILES, TILES, TILE_CODES);
        set_colour(BW_RED, 0x000A);                      /* loc_D392: bright crimson red */
        set_colour(BW_DARK_RED, 0x0004);                 /* loc_D392: dark red */
        set_colour(BW_BLACK, 0x0000);                    /* loc_D392: black core */
    }
    if (t >= BLACK_WAVE_DELAY && t < BLACK_WAVE_END) {
        u32 phase = (t - BLACK_WAVE_DELAY) % 6;
        if (phase == 0) {
            restore_wave_area();
            for (u32 i = 0; i < 7; i++) {
                draw_wave_piece(&WAVE_FRAME_A[i], 0);
                draw_wave_piece(&WAVE_FRAME_A[i], 1);
            }
        } else if (phase == 3) {
            restore_wave_area();
            for (u32 i = 0; i < 8; i++) {
                draw_wave_piece(&WAVE_FRAME_B[i], 0);
                draw_wave_piece(&WAVE_FRAME_B[i], 1);
            }
        }
    }
    if (t >= BLACK_WAVE_END) {
        restore_wave_area();
        FIGHT->black_wave = 0;
        return;
    }
    FIGHT->black_wave = frame + 1;
}

/* Between two pictures. */
void next_zio_colours(void)
{
    static const u16 gem[10] = {0x0EAE, 0x0EAE, 0x0EAE, 0x0A6E, 0x062E, 0x020C, 0x0008, 0x020C, 0x062E, 0x0A6E};
    static const u16 eyes[4][2] = {{0x064E, 0x0208}, {0x020A, 0x0204}, {0x064E, 0x0208}, {0x0A8E, 0x062C}};
    u32 time = FIGHT->wave_time++;

    step_black_wave();
    if (FIGHT->white) {
        if (time & 1 || (ZIO_SCENE && ZIO_STATE == 0))  /* the story waits a little with a white screen */
            return;
        FIGHT->white--;
        background_colours();
        FIGHT->new_colours |= BACKGROUND_FLASHES;
        zio_colours();
        return;
    }
    if (!FIGHT->face && appears_in_the_story())
        FIGHT->face = 1;
    if (FIGHT->face && FIGHT->face < WHOLE_FACE && time % 6 == 0) {
        FIGHT->face++;
        zio_colours();
    }
    if (time % 3)
        return;
    set_colour(LINE_ZIO + GEM, gem[time / 3 % 10]);
    if (FIGHT->face == WHOLE_FACE)
        for (u32 i = 0; i < 2; i++)
            set_colour(LINE_FACE + FIRST_EYE + i, eyes[time / 3 & 3][i]);
}
