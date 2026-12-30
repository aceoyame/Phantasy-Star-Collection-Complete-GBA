/*
 * shop.c - shops and inns as in the original: the keeper's face, in a shop also his greeting and what a thing is while it is chosen.
 * The GBA version had none of the three.
 *
 * The shop builds its screen in memory like every window (show_page.c), so everything goes into that picture, and windows that open
 * later cover the face as they do in the original.  The face has the third line of the map's colours, which the picture has at 20h.
 * The words are the original's own.
 *
 * The room of the other code of this folder is full, so this is built by itself (__init__.py, furnish_shop) and reaches the
 * two routines it needs by their addresses.
 */
#include "original.h"

#define PAGE ((u8 *)0x0202A000)                              /* one byte for each dot */
#define SHOP_GROUP (*(volatile u8 *)0x0200ECD0)              /* with the shop's number: whose face */
#define INN_NUMBER (*(volatile u8 *)0x0200ECD1)
#define BEGIN_PICTURE ((void (*)(void))0x088532FC)           /* starts a new picture on top of the field */
#define SCRATCH ((u32 *)0x0203B000)                          /* free while people trade */
#define FIRST_CHOICE (*(volatile u8 *)0x0203B600)            /* GREETING from coming in until BUY or SELL is chosen */
#define DRAW_WINDOW ((void (*)(int, int, int, int, int *, int *, int *, int *))0x08806FA8)
#define DRAW_STRING ((void (*)(int, int, u32))0x08CA4674)    /* an address of the original */
#define GOODS ((u32 (*)(u32 shop, u32 row))0x08865260)       /* the number of a thing; 255: no more */
#define CHOOSE ((int (*)(u32 shop, u32 goods))0x08C99F2C)    /* the player picks BUY or SELL, or a thing */
#define SHOW_PAGE ((void (*)(void))0x088280AC)               /* goes to show_page.c */
#define UNPACK ((void (*)(u32, u32, u32 *, u16 *))GET_TILES_AT)      /* get_tiles of unpack.c */

enum { FACE_X = 30, FACE_Y = 31, FACE_COLOURS = 0x20, GREETING = 0x5A, ROOM = 80, SELL_LIST = 0x08C9B408 };
/* in the original: */
enum {
    FACE_TABLES = 0x67FFE, KINDS_OF_SHOPS = 0x68136 /* two bytes each: manner of speaking, goods */, NAMES_OF_GOODS = 0x68198,
    ANYTHING_ELSE = 0x68354 /* by manner of speaking */, WHAT_TO_SELL = 0x68344 /* the same */, FIRST_DESCRIPTION = 0x2AC943 /* of thing 1; they follow each other */,
    WELCOME = 0x2AC26E, WELCOME_TO = 0x2AC49C, STORE = 0x2AC284, STORE_AND_QUESTION = 0x2AC4AC,
};

static void draw_face(u32 shop)
{
    u32 group = SHOP_GROUP == 2 ? 1 : SHOP_GROUP;
    u16 codes[256];
    UNPACK(long_at(long_at(FACE_TABLES + 4 * group) + 4 * shop), 36, SCRATCH, codes);
    const u32 *tile = SCRATCH;
    for (u32 row = 0; row < 6; row++)
        for (u32 column = 0; column < 6; column++) {
            u8 *to = PAGE + (FACE_Y + 8 * row) * SCREEN_W + FACE_X + 8 * column;
            for (u32 line = 0; line < 8; line++, to += SCREEN_W) {
                u32 dots = *tile++;
                for (u32 x = 0; x < 8; x++, dots >>= 4)
                    if (dots & 15)
                        to[x] = FACE_COLOURS + (dots & 15);
            }
        }
}

/* A line for DRAW_STRING: like the original's cartridge it stands backwards, from its last byte down. */
typedef struct {
    u8 bytes[ROOM];
    u32 length;
} Line;

static void add(Line *line, u32 from)
{
    for (u32 c = byte_at(from); c != 0xFF && line->length < ROOM - 1; c = byte_at(++from))
        line->bytes[ROOM - 1 - line->length++] = c == 0xFD ? 0xFC : c;          /* FDh waits for a button: a new line here */
}

/* The window at the lower edge, where the shop also asks its questions. */
static void say(Line *line)
{
    int x, y, width, height;
    line->bytes[ROOM - 1 - line->length] = 0xFF;
    DRAW_WINDOW(3, 20, 33, 5, &x, &y, &width, &height);
    DRAW_STRING(x + 6, y + 5, 0x08BA815Bu - (u32)&line->bytes[ROOM - 1]);
}

/* The shop's picture is ready.  goods: 0 on BUY / SELL, else the things are listed and the cursor is at `row`.
 * caller: where the routine that drew the picture goes back to; SELL_LIST while what can be sold is listed beside it. */
void shop_picture(u32 shop, u32 row, u32 goods, u32 caller)
{
    Line line;
    line.length = 0;
    draw_face(shop);
    if (goods) {
        u32 thing = GOODS(shop, row);
        if (thing != 255) {
            u32 from = FIRST_DESCRIPTION;
            for (u32 n = 1; n < thing; n++)
                while (byte_at(from++) != 0xFF)
                    ;
            add(&line, from);
        }
    } else {
        u32 manner = byte_at(KINDS_OF_SHOPS + 2 * shop);
        if (caller == SELL_LIST) {
            add(&line, long_at(WHAT_TO_SELL + 4 * manner));
        } else if (FIRST_CHOICE == GREETING) {
            add(&line, manner ? WELCOME_TO : WELCOME);
            add(&line, long_at(NAMES_OF_GOODS + 4 * byte_at(KINDS_OF_SHOPS + 1 + 2 * shop)));
            add(&line, manner ? STORE_AND_QUESTION : STORE);
        } else {
            add(&line, long_at(ANYTHING_ELSE + 4 * manner));
        }
    }
    if (line.length)
        say(&line);
    SHOW_PAGE();
}

/* The first BUY / SELL after coming in. */
int shop_first_choice(u32 shop, u32 goods)
{
    FIRST_CHOICE = GREETING;
    int chosen = CHOOSE(shop, goods);
    FIRST_CHOICE = 0;
    return chosen;
}

/* IV-07: show current meseta in the upper right while at an inn. */
static void draw_meseta(void)
{
    const volatile u8 *m = (const volatile u8 *)0x0200F438u;
    u32 meseta = (u32)m[0] << 24 | (u32)m[1] << 16 | (u32)m[2] << 8 | m[3];
    static const u32 pow10[8] = { 10000000u, 1000000u, 100000u, 10000u, 1000u, 100u, 10u, 1u };
    Line line;
    line.length = 0;
    int started = 0;
    for (u32 i = 0; i < 8; i++) {
        u32 d = 0, p = pow10[i];
        while (meseta >= p) {
            meseta -= p;
            d++;
        }
        if (d || started || i == 7) {
            line.bytes[ROOM - 1 - line.length++] = (u8)(0x40 + d);
            started = 1;
        }
    }
    line.bytes[ROOM - 1 - line.length++] = 0x00;        /* space */
    line.bytes[ROOM - 1 - line.length++] = 0x0D;        /* M */
    line.bytes[ROOM - 1 - line.length++] = 0x13;        /* S */
    line.bytes[ROOM - 1 - line.length++] = 0x14;        /* T */
    line.bytes[ROOM - 1 - line.length] = 0xFF;
    int x, y, width, height;
    DRAW_WINDOW(23, 5, 13, 2, &x, &y, &width, &height);
    DRAW_STRING(x + 6, y + 3, 0x08BA815Bu - (u32)&line.bytes[ROOM - 1]);
}

/* The inn starts a new picture: keeper's face, meseta, and (at YES/NO, 0x08C987C4) the question. */
void inn_picture(u32 caller)
{
    BEGIN_PICTURE();
    draw_face(INN_NUMBER);
    draw_meseta();
    if (caller == 0x08C987C4u) {
        Line line;
        line.length = 0;
        add(&line, 0x2AC101u);                          /* "Would you care to stay?" */
        say(&line);
    }
}
