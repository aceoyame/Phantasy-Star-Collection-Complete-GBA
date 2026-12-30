/* checksums.c - every game plays for a while without a window; prints check sums of all pictures and of all sound.
 *
 *     checksums COLLECTION.gba [frames for each game]
 *
 * Another compiler or another system has to print the same: the games compute with whole numbers only.  docs/parts/PORTABLE.md says how
 * to compare the Windows version with the one of this computer. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "collection.h"
#include "game.h"
#include "keys.h"

static uint32_t picture[MOST_PIXELS];
static int16_t sound[2 * MOST_SAMPLES];
static uint32_t picture_sum, sound_sum;

static uint32_t add(uint32_t sum, const void *data, size_t size)          /* FNV-1a */
{
    for (const uint8_t *at = data, *end = at + size; at < end; at++)
        sum = (sum ^ *at) * 16777619u;
    return sum;
}

static void run_frames(int frames, unsigned buttons)
{
    while (frames--) {
        struct Frame frame = collection_run_frame(buttons, picture, sound);
        picture_sum = add(picture_sum, picture, frame.width * frame.height * sizeof *picture);
        sound_sum = add(sound_sum, sound, frame.samples * 4);
    }
}

static int press(const char *word)
{
    struct Keys keys = read_keys(word);

    run_frames(keys.hold, keys.buttons);
    run_frames(keys.wait, 0);
    return keys.hold + keys.wait;
}

static void play(int main_row, int second_row, int frames)
{
    static const char *const always[] = { "S:8:112", "A:8:52", "A:8:52", "D:20:40", "R:20:40", "A:8:112", "B:8:52" };

    memset(save_memory, 0xFF, SAVE_SIZE);
    press("400");
    press("S:10:200");
    for (int i = 0; i < main_row; i++)
        press("D:6:60");
    press("A:6:200");
    for (int i = 0; i < second_row; i++)
        press("D:6:40");
    if (second_row >= 0)
        press("A:6:200");
    picture_sum = sound_sum = 2166136261u;
    for (int step = 0; frames > 0; step++)
        frames -= press(always[step % 7]);
    printf("%-32s pictures %08X  sound %08X\n", collection_running_game() ? collection_running_game() : "no game", picture_sum, sound_sum);
    fflush(stdout);
}

int main(int count, char **words)
{
    enum { MAIN_GAMES = 4, MORE_GAMES = 10 };
    int frames = count > 2 ? atoi(words[2]) : 3600;
    uint8_t *rom = malloc(COLLECTION_SIZE);
    FILE *file = count > 1 ? fopen(words[1], "rb") : 0;

    if (!rom || !file || fread(rom, 1, COLLECTION_SIZE, file) != COLLECTION_SIZE ||
        fgetc(file) != EOF || !collection_rom_layout_ok(rom, COLLECTION_SIZE)) {
        fprintf(stderr, "usage: checksums COLLECTION.gba [frames]\n");
        return 1;
    }
    for (int game = 0; game < MAIN_GAMES + MORE_GAMES; game++) {
        if (!games[game].start) {
            printf("SKIP: %s (input disabled or missing)\n", games[game].title);
            continue;
        }
        collection_start(rom);
        play(game < MAIN_GAMES ? game : MAIN_GAMES, game < MAIN_GAMES ? -1 : game - MAIN_GAMES, frames);
        collection_end();
    }
    fclose(file);
    free(rom);
    return 0;
}
