/* ps2_nei_scenes.c - Phantasy Star II: the scenes of Nei's story.  The words are in nei_script.txt.
 *
 * Every picture is optional.  Where one is missing, the game's own portraits stand in its place (docs/ART.md). */
#include "scene.h"
#include "ps2.h"
#include "ps2_nei.h"
#include "nei_text.h"

enum { LEFT, RIGHT, NOBODY = -1, GRANDMA = 0x0B };        /* 0Bh: the portrait of the woman in the Clone Labs */
enum { SOUND_REVIVED = 0xA6, SONG_LAB = 0x8F, SONG_FIRST = 0x81, SONG_LAST = 0x97 };

static void clear_picture(void)
{
    sc_clear(0, 0, 30, 14);
}

static void fade_out(void)
{
    sc_quiet();
    sc_light(0, 16, 0);
}

static void fade_in(void)
{
    sc_light(16, 0, 0);
}

/* Shows a picture, or the portraits of two people if there is none. */
static void show_picture(int slot, int left, int right)
{
    if (sc_art(slot)) {
        sc_show(slot, 1, 0);
        return;
    }
    if (left != NOBODY)
        sc_portrait(LEFT, left);
    if (right != NOBODY)
        sc_portrait(RIGHT, right);
}

/* Nei talks with somebody. */
void scene_talk(const char *text, int who)
{
    scene_bond(text, who, 0);
}

/* Acknowledge the point within the scene, avoiding a second field modal. */
void scene_bond(const char *text, int who, const char *status)
{
    sc_open();
    show_picture(ART_TALK, NEI, who);
    sc_say(text);
    if (status)
        sc_say(status);
    sc_close();
}

/* Climatrol: the others step up beside Nei. */
void scene_together(void)
{
    int second = PARTY_LAST >= 2 ? PARTY(2) : HERO, third = PARTY_LAST >= 3 ? PARTY(3) : second;
    int has_picture = sc_art(ART_TOGETHER);

    sc_companions[0] = second;
    sc_companions[1] = third;
    sc_open();
    show_picture(ART_TOGETHER, NEI, NOBODY);
    sc_say(TEXT_TOGETHER1);
    if (second != HERO) {
        if (!has_picture)
            sc_portrait(RIGHT, second);
        sc_say(TEXT_TOGETHER2);
    }
    if (third != HERO && third != second) {
        if (!has_picture)
            sc_portrait(RIGHT, third);
        sc_say(TEXT_TOGETHER3);
    }
    if (!has_picture)
        sc_portrait(RIGHT, HERO);
    sc_say(TEXT_TOGETHER4);
    sc_close();
}

/* The Clone Labs: Nei comes back. */
void scene_waking(void)
{
    int song = SONG_PLAYING;

    /* the woman of the labs lets the hero in */
    sc_open();
    sc_song(SONG_LAB);
    sc_portrait(LEFT, GRANDMA);
    sc_portrait(RIGHT, HERO);
    sc_say(TEXT_LAB1);
    fade_out();

    /* a night beside the tank */
    sc_portrait(LEFT, NOBODY);
    sc_portrait(RIGHT, NOBODY);
    show_picture(ART_LAB, NOBODY, HERO);
    fade_in();
    sc_say(TEXT_LAB2);
    fade_out();

    /* he calls her */
    clear_picture();
    show_picture(ART_STILL, NOBODY, NOBODY);
    fade_in();
    sc_wait(40);
    sc_say(TEXT_LAB3);
    sc_quiet();
    sc_wait(50);

    /* a flash, and she opens her eyes */
    sc_song(SOUND_REVIVED);
    sc_light(0, 16, 1);
    clear_picture();
    show_picture(ART_AWAKE, NEI, NOBODY);
    sc_wait(20);
    sc_light(16, 0, 1);
    sc_wait(60);
    sc_say(TEXT_LAB4);
    fade_out();

    /* together again */
    clear_picture();
    show_picture(ART_REUNION, NEI, HERO);
    fade_in();
    sc_say(TEXT_LAB5);
    if (sc_art(ART_HOME)) {
        fade_out();
        clear_picture();
        sc_show(ART_HOME, 1, 0);
        fade_in();
    }
    sc_say(TEXT_LAB6);
    fade_out();

    /* a word about her old things */
    clear_picture();
    sc_portrait(LEFT, GRANDMA);
    sc_portrait(RIGHT, HERO);
    fade_in();
    sc_say(TEXT_LAB7);
    sc_close();
    if (song >= SONG_FIRST && song <= SONG_LAST)
        sc_song(song);
}
