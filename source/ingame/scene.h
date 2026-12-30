/* scene.h - scenes of their own for Phantasy Star II: a black screen with pictures or the game's portraits, text below. */
#ifndef SCENE_H
#define SCENE_H

#include "hw.h"

/* The places for pictures, see docs/ART.md.  An empty place shows nothing. */
enum Art { ART_LAB, ART_STILL, ART_AWAKE, ART_REUNION, ART_EARTHMEN, ART_TALK, ART_TOGETHER, ART_HOME, ART_SLOTS };

void sc_open(void);                                       /* fades out the field and keeps what the scene covers */
void sc_close(void);

int sc_art(int slot);                                     /* is there a picture in this place? */
void sc_show(int slot, int column, int row);
void sc_portrait(int side, int who);                      /* 0 left, 1 right; who < 0 takes it away */
void sc_clear(int column, int row, int width, int height);

/* Shows text letter by letter.  \n = next line, \f = wait and begin a new page; \1 to \7 and \20 (octal, the hero) are names of
 * the party, \16 and \17 the two people in sc_companions. */
void sc_say(const char *text);
void sc_quiet(void);                                      /* closes the text window */
extern int sc_companions[2];

void sc_light(int from, int to, int white);               /* 0 = normal, 16 = black or white */
void sc_wait(int frames);
void sc_song(int number);

/* The page in the ending: a tall picture at the right that moves up slowly, lines of text at the left.  Begins and ends in
 * black. */
void sc_page(int slot, const char *const *lines, int count);

/* ---- for the two files that draw: scene_screen.c on the GBA and portable/collection/scene_portable.c ---- */

/* A picture as art/psc_art.py writes it into the ROM.  The addresses are those of the GBA; tiles and map are packed. */
struct ArtEntry {
    u32 tiles, more_tiles, map, palette;                  /* more_tiles: from number ART_LOW_TILES on, 0 if there are none */
    u8 width, height;                                     /* in letters */
    u16 tile_count, banks;                                /* banks = palettes of 16 colours */
};
enum { ART_LOW_TILES = 0x126 };
const struct ArtEntry *sc_find_art(int slot);             /* 0: the place is empty */

/* A portrait of the game.  scene.c has a list of them (ps2_portraits.h). */
struct Portrait {
    u8 id, first_tile;                                    /* the map counts its tiles from first_tile */
    u16 map;                                              /* 10 x 10 tiles */
    u32 tiles;                                            /* packed, see sc_unpack_portrait_tile() */
    u16 palette[16];
};
enum { PORTRAIT_TILES = 105, PORTRAIT_SIZE = 10 };        /* tiles in the cartridge, and letters along each side */
const struct Portrait *sc_find_portrait(int who);         /* 0: there is none */
u32 sc_unpack_portrait_tile(u32 address, u8 bytes[32]);   /* returns the address of the next tile, 0 at the end */

#endif
