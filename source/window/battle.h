/*
 * battle.h - what the parts of PSIV's battle picture share.
 *
 * The original shows a battle on 320x224 dots.  The GBA version squeezed that to 240x160: three quarters across, five sevenths
 * down.  But all fighters stand in the middle 240 columns, and everything between line 42 and line 170 is worth seeing; the
 * rest is covered by windows.  So we show those 240x128 dots at full size, with the status window of the GBA version below.
 *
 * Nine enemies fill the whole picture of the original: Dark Force's three forms, the Profound Darkness's three forms, and Zio with
 * the face above him.  They and their battlefields are shown at three quarters: of four dots and of four lines the last one is
 * left out.  Only the party stands at full size before them.  In the names of our routines these fights are "wide".
 *
 *     battle.c               a fight from its beginning to its end, memory, fast code
 *     battle_background.c    the background
 *     battle_last.c          the last battle: waves behind the Profound Darkness, and how it changes its form
 *     battle_end.c           how Dark Force and the Profound Darkness die
 *     battle_zio.c           Zio's colours, and the face above him
 *     battle_enemies.c       enemies: which picture their moving parts have, how they vanish, their colours, the flash of a hit
 *     battle_party.c         the party
 *     battle_status.c        the window with hit points: drawn only if something has changed
 *     battle_redraw.c        what changes between two pictures
 *     battle.s               the ways from the game's code to ours
 *     battle_places.txt      single instructions of the game that know where something stands
 *
 * The game puts a new picture together from scratch only when a window opens or somebody acts: background, party, enemies,
 * windows.  Between that it asks for the parts that change (battle_redraw.c).
 */
#ifndef BATTLE_H
#define BATTLE_H
#include "original.h"

/*
 * Three flags say what is different from Stage26.  Without any of them this is Stage26, byte for byte.
 *
 *     MIXED_BATTLES     see below
 *     SMALL_FIELDS      some battlefields stay as the GBA version has them, a bit for each: battle_background.c
 *     IGGLANOVA_TOO     the first story fight is drawn like all others: battle.c
 *
 * MIXED_BATTLES: the ROM keeps the fights of the GBA version, with their smaller picture, and only some enemies are shown as in Stage26
 * (battle_choice.py says which ones; mixed.py puts this into the ROM).  Then every fight belongs either to the game's own routines or to
 * ours, and that is decided when its first picture begins: battle.c, choose_renderer().  Every way from the game into these files asks
 * WHOSE_FIGHT first.  Party, windows and effects stand where the GBA version has them, so in our fights, too, the enemies' feet are in
 * its line 85 and the party begins in line 91.  Without MIXED_BATTLES nothing of this exists.
 */
#ifdef MIXED_BATTLES
#define WHOSE_FIGHT (*(volatile u32 *)0x0203ABFC)       /* battle.s knows this place and OUR_FIGHT */
enum { OUR_FIGHT = 0x5E000000, GAMES_FIGHT = 0x5D000000, UNDECIDED_FIGHT = 0x5F000000 };
#define FIGHT_IS_OURS (WHOSE_FIGHT == OUR_FIGHT)
int is_ours(u32 kind);
#else
#define FIGHT_IS_OURS 1
static inline int is_ours(u32 kind) { (void)kind; return 1; }
#endif

enum { LEFT = 40, TOP = 42 };                           /* this dot of the original's screen is our upper left one */

#define PAGE ((u8 *)0x0202A000)                         /* the picture is put together here, one byte per dot */
#define PALETTE ((u16 *)0x02023400)                     /* its 256 colours */
#define PALETTE_IS_READY (*(volatile u8 *)0x02028F95)   /* 0 until the first picture of a fight is finished */
enum { LINE_BACKGROUND = 0x00, LINE_WINDOWS = 0x60 };   /* 16 colours each. The first is where the game had its own battlefield, so its moves tint
                                                         * it; 20h is for their drawings.  The second is line 3 of the original, for windows and party.
                                                         * B0 is not free: the cockpits of the vehicles have their colours there. */
enum { WHITE = 0x50 };

/* Only this part of the page is to be drawn, if the game says so. */
#define CLIPPED (*(volatile u8 *)0x02028D10)
#define CLIP_X0 (*(volatile int *)0x020240C4)
#define CLIP_X1 (*(volatile int *)0x020240C8)
#define CLIP_Y0 (*(volatile int *)0x020240CC)
#define CLIP_Y1 (*(volatile int *)0x020240D0)
struct Box { int x0, y0, x1, y1; };                     /* columns x0 to x1 - 1, lines y0 to y1 - 1 */
struct Box clip(void);
void set_clip(struct Box box);

/* The game's two lines of colours for enemies begin here.  In our picture every enemy has a line of his own, so that he can flash
 * without being drawn again. */
enum { FIRST_ENEMY_LINE = 0xC0 };
#define ENEMY_LINE(place) (0xF0403010u >> (place) * 8 & 0xFF)

enum { DARK_FORCE = 130, PROFOUND_DARKNESS = 133, ZIO = 139, ZIO_AGAIN = 140, ZIO_IN_THE_STORY = 152 };      /* kinds */
int in_a_fight(void);                                   /* battle.c */
void paste_nothing(const u8 *from, u8 *to, u32 bytes), hide_standing_enemy(const u8 *from, u8 *to, u32 bytes);
int is_wide(u32 kind);
u32 wide_kind(void);                                    /* of the wide enemy in this fight, or 0 */
void choose_renderer(void);                             /* only with MIXED_BATTLES */
void igglanova_like_others(u32 battlefield);            /* only with IGGLANOVA_TOO */
void colours_of_absent_enemies(void);                   /* battle_enemies.c, only with IGGLANOVA_TOO */

u32 fight_and_keep_map(u32 (*fight)(u32), u32 argument);                /* map_tiles.c */

/* ---- the game's own routines ---- */

#define WAIT_FOR_PICTURE ((void (*)(void))0x088694E0)
#define PLAY ((void (*)(u32))0x08866600)
#define SOUND_WANTED ((volatile u8 *)0x0200500A)
void play(u32 sound);
#define NEW_PICTURE ((void (*)(void *, u32, u8 *, u32, u32))(0x0883044C | 1))   /* party, how many, enemies, target, who acts */
#define SHOW_PICTURE ((void (*)(void))(0x087F9C98 | 1))
enum { NOBODY = 255 };

/* ---- variables of the game ---- */

#define ENEMY_COUNT (*(const volatile u32 *)0x02024000)
#define ENEMY_RECORDS (*(const u8 *const volatile *)0x02024044)
#define ENEMY_RECORD(place) (ENEMY_RECORDS + 62 * (place))      /* begins with the hit points, 16 bits; at 20: */
enum { KIND = 20, KINDS = 153 };
#define ENEMY_PLACE ((const volatile u8 *)0x02028D06)   /* bits 0-6: middle, in tiles; bit 7: second line of colours */
#define ENEMY_KNOWN ((const volatile u8 *)0x02028D14)   /* its moving parts are prepared, for this kind */
#define ENEMY_KIND  ((const volatile u8 *)0x02028D18)
#define ENEMY_DISSOLVES (*(const volatile u8 *)0x02028D13)      /* a bit for each place: defeated and just vanishing */

/* The fight against Zio in the story: is it that, and how far has it come?  0: everything is white; from 4 on the face is there. */
#define ZIO_SCENE (*(const volatile u8 *)0x0200EE68)
#define ZIO_STATE (*(const volatile u8 *)0x0200EE98)

/* The art of the enemies, prepared by the GBA version. */
struct EnemyArt { u32 moving, moving_size, still, still_size, map, cells, columns, rows; };     /* offsets and sizes in bytes */
#define ENEMY_ART     ((const struct EnemyArt *)0x08CD435C)
#define MOVING_TILES  ((const u8 *)0x08CD567C)          /* 32 bytes for each tile */
#define STILL_TILES   ((const u8 *)0x08D1D95C)
#define ENEMY_MAPS    ((const u8 *)0x08D3EA3C)

/* Lines of our picture: the enemies stand on the first one, where the party begins; the status window begins at PARTY_END. */
#ifdef MIXED_BATTLES
enum { FLOOR_LINE = 85, PARTY_TOP = 91, PARTY_SIZE = 36, PARTY_END = 125 };
#else
enum { FLOOR_LINE = 120 - TOP, PARTY_TOP = 120 - TOP, PARTY_SIZE = 48, PARTY_END = 125 };
#endif

/*
 * Memory that nothing else uses during a fight.  The field unpacks its map there when it comes back.
 *
 * The background is unpacked when the fight begins: 128 lines above the status window and 12 beside it.  The first 102 lines
 * stand in the picture memory behind the page that we see, up to the place where the field keeps the tiles of its figures; the
 * field loads its own things there again.
 */
enum { LINES = 140, LINES_IN_VRAM = 102, PLACES = 4, MOST_CELLS = 180, MOST_CELLS_OF_A_WIDE_ONE = 600 };
struct Drawn { u16 kind; s16 x, y; u16 cells[]; };      /* what the page shows of an enemy: battle_enemies.c */
enum { DRAWN_SIZE = 3 + MOST_CELLS };
/* The waves behind the Profound Darkness: 24 dots that repeat, 24 lines that repeat; they are to be seen in the first 90 lines. */
enum { WAVE_DOTS = 24, WAVE_ROWS = 24, WAVE_LINES = 90, LINE_WAVES = 0x30 };
struct FightMemory {
    u32 background, samples;                            /* number of the unpacked background + 1, and a sum over some of its dots */
    u32 flashing, new_colours;                          /* a bit for each enemy that is white just now, or that has to become so */
    u32 step, time;                                     /* of the battlefield's colours, if they change */
    u32 one_is_casting;                                 /* and stands alone: battle_party.c */
    u32 handler;                                        /* the game's own, while the waves have theirs: battle_last.c */
    u32 lines[LINES - LINES_IN_VRAM][SCREEN_W / 4];
    u32 behind[2][PARTY_SIZE * PARTY_SIZE / 4];         /* what is behind a member of the party */
    struct Pose { u16 who, pose, cells[42]; } poses[5]; /* the maps of the last poses */
    u16 drawn[PLACES][DRAWN_SIZE];                      /* a struct Drawn for each enemy; a wide one is alone and takes all of it */
    u8 wave[WAVE_ROWS][WAVE_DOTS];                      /* colour numbers */
    u16 wave_colours[WAVE_ROWS][2 * WAVE_DOTS];         /* the same as colours, twice side by side */
    u32 waves, wave_time;                               /* 1 while they move */
    u16 sky_line[SCREEN_W / 2];                         /* a line of it without the enemy: the numbers of the columns */
    u8 sky_moves[WAVE_LINES];                           /* battle_last.c */
    u8 white, party_is_away;                            /* at least so bright (0 to 7) are the colours now; nobody of the party is there */
    u8 face;                                            /* so bright (0 to 7) is the face above Zio; 0: it is not there */
    u8 party_comes_later, status_stays;                 /* battle_party.c, battle_status.c */
    u8 red, nothing_is_left;                            /* battle_end.c: so much redder (0 to 7) is everything; the picture stays white */
    u32 beam_time, beam, chance;                        /* frames since the first beam + 1; where the last one stands; a random number */
    u32 status, status_dots;                            /* what the status window shows, and a sum of its dots */
    u8 first_slot;                                      /* the colour the battlefield's dots 1 use: battle_background.c */
    u32 destruct;                                       /* frames of Destruct so far + 1; 0 when it is not on: battle_destruct.c */
    u32 black_wave;                                     /* frames of BLACK WAVE so far + 1; 0 when off: battle_zio.c */
    u32 casting, current_combo;                          /* party slot mask and active combination */
};
_Static_assert(sizeof(struct FightMemory) <= 0x4BF4, "fight overlaps the three words of MIXED_BATTLES (battle.c) and the IV-23 dirty-tile queue at 0x0203AC00");
#define FIGHT ((struct FightMemory *)0x02036000)
#define DRAWN(place) ((struct Drawn *)FIGHT->drawn[place])

#define BACKGROUND_LINE(line) ((line) < LINES_IN_VRAM ? (u32 *)0x0600A000 + (line) * (SCREEN_W / 4) : FIGHT->lines[(line) - LINES_IN_VRAM])

/* battle_background.c */
void background_box(struct Box box);
void background_colours(void);
void before_a_change(void);                             /* the enemy in the background: battle_enemies.c */
void after_a_change(void);
int next_background_colours(void);
u32 at_least(u32 colour, u32 white);                    /* a colour of the original, at least so bright: 0 to 7 */
void unpack_background(u32 number);

/* battle_enemies.c */
void prepare_enemies(void);                             /* a new fight begins */
void background_was_drawn(struct Box box);              /* over everything that stood there */
void all_enemies_were_covered(void);                    /* the same for the whole page */
void draw_changed_cells(u32 place, struct Box *changed);        /* makes the box wider by what it draws */
void draw_low_enemies(void);                            /* those that reach down to the party */
int low_enemies_are_there(void);
void draw_wide_enemy_into_background(void);             /* for battle_last.c */
void take_wide_enemy_away(void);                        /* for battle_end.c */
enum { BACKGROUND_FLASHES = 0x10 };
void flash(u32 white);                                  /* a bit for each enemy, and the background; 0: everybody has his own colours */

/* battle_last.c */
void prepare_waves(void);
void next_wave(void);                                   /* between two pictures */
void wave_colours(void);                                /* the battlefield has new colours */
void stop_waves(void);

/* battle_status.c */
int status_window_stays(void);

/* battle_zio.c */
enum { LINE_ZIO = 0x30, LINE_FACE = 0x40, ROWS_OF_THE_FACE = 8 };
int is_zio(u32 kind);
int zios_face_is_there(void);
void zio_acts(u32 kind, u32 skill);
void next_beam(void);                                   /* between two pictures */
void zio_colours(void);
void orb_picture(u32 frame);
void next_destruct_colours(void);                       /* battle_destruct.c: between two pictures */
void next_zio_colours(void);                            /* between two pictures */

/* battle_party.c */
void draw_party_member(u32 place, u32 who);
void prepare_party(void);
void draw_party(void);
int others_came_or_went(void);                          /* because somebody uses a technique, or has done so */

/*
 * The routines that draw dots run in the fast memory.  There is no room on the stack; but the routine of the field that changes
 * the colours of water, lamps and so on has nothing to do in a fight, and lends us its place.  Such routines are ARM code and
 * must not call anything.
 */
#define FAST_IN_FIGHTS __attribute__((target("arm"), section(".fast.fight"), noinline, optimize("O2")))
#define FAST_ROOM 0x030032B0
/* Some of them are needed in every fight, the others either in wide fights or in all others: they take turns. */
#define FAST_IN_OTHER_FIGHTS __attribute__((target("arm"), section(".fast.other"), noinline, optimize("O2")))
#define FAST_IN_WIDE_FIGHTS  __attribute__((target("arm"), section(".fast.wide"), noinline, optimize("O2")))
extern const u32 fight_code[], other_code[], other_code_end[], wide_code[], wide_code_end[];    /* link.ld */
#define IN_FAST_ROOM(routine) ((__typeof__(&(routine)))((u32)&(routine) - (u32)fight_code + FAST_ROOM))
#define WIDE_IN_FAST_ROOM(routine) ((__typeof__(&(routine)))((u32)&(routine) - (u32)wide_code + (u32)other_code - (u32)fight_code + FAST_ROOM))
void prepare_fast_room(void);                           /* the kinds of the enemies are known now */

#endif
