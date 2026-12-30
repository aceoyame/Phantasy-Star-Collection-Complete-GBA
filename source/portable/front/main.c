/* main.c - Phantasy Star Collection as an ordinary program with a window.
 *
 *     phantasy_star [COLLECTION.gba [SAVE.sav]]
 *
 * COLLECTION.gba is the finished ROM; pictures, texts and tables of the games are read from it.  Without a name it is the file
 * collection.gba in the current folder, and if there is none, the program asks.
 * SAVE.sav is the save file of the collection, the same one that an emulator uses.  Without a name it is called like the ROM, with
 * the ending .sav.  Beside it there is SAVE_more.sav for what the GBA version has no room for.
 *
 * The keys are at the top of window_sdl.c and window_windows.c.  Esc goes back to the lists, and there it ends the program.  F2-F5 change the display settings and F11 fills the screen. Settings are kept in SAVE_window.txt. */
#include <stdio.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "collection.h"
#include "scale.h"
#include "window.h"
#include "save_atomic.h"

static int read_file(const char *path, void *data, size_t size)
{
    FILE *file = fopen(path, "rb");
    if (!file)
        return 0;
    int complete = data && fread(data, 1, size, file) == size &&
                   fgetc(file) == EOF && !ferror(file);
    if (fclose(file) != 0)
        complete = 0;
    return complete;
}

/* ---- the save files: that of the GBA version, and one for the rest of the save memory ---- */

static struct SaveFile {
    const char *path;
    size_t start, size;                       /* its part of the save memory */
} save_files[] = { { 0, 0, GBA_SAVE_SIZE }, { 0, GBA_SAVE_SIZE, SAVE_SIZE - GBA_SAVE_SIZE } };
enum { SAVE_FILES = sizeof save_files / sizeof *save_files };

static uint8_t stored[SAVE_SIZE];             /* what is in the files */

static int read_collection(const char *path, void *data)
{
    return read_file(path, data, COLLECTION_SIZE) && collection_rom_layout_ok(data, COLLECTION_SIZE);
}

static int read_saves(void)
{
    for (int i = 0; i < SAVE_FILES; i++) {
        struct SaveFile *file = &save_files[i];
        FILE *fp = fopen(file->path, "rb");
        if (!fp) {
            /* Only absence is a new save. Never erase a save because an
             * existing file could not be opened. */
            if (errno != ENOENT)
                return 0;
            memset(stored + file->start, 0xFF, file->size);
            continue;
        }
        int valid = fread(stored + file->start, 1, file->size, fp) == file->size;
        if (valid)
            valid = fgetc(fp) == EOF && !ferror(fp);
        if (fclose(fp) != 0)
            valid = 0;
        if (!valid)
            return 0;
    }
    memcpy(save_memory, stored, SAVE_SIZE);
    return 1;
}

static int write_saves(void)
{
    int all_saved = 1;

    for (int i = 0; i < SAVE_FILES; i++) {
        struct SaveFile *save = &save_files[i];
        if (!memcmp(stored + save->start, save_memory + save->start, save->size))
            continue;
        if (save_atomic(save->path, save_memory + save->start, save->size))
            memcpy(stored + save->start, save_memory + save->start, save->size);
        else
            all_saved = 0;             /* retry dirty bytes on the next save */
    }
    return all_saved;
}

/* The same path with another ending. */
static char *with_ending(const char *path, const char *ending)
{
    const char *dot = strrchr(path, '.'), *folder = strpbrk(dot ? dot : "", "/\\");
    size_t length = dot && !folder ? (size_t)(dot - path) : strlen(path);
    size_t suffix = strlen(ending);
    if (length > SIZE_MAX - suffix - 1)
        return NULL;
    char *result = malloc(length + suffix + 1);
    if (!result)
        return NULL;

    memcpy(result, path, length);
    strcpy(result + length, ending);
    return result;
}

/* ---- the window: remembered in a file of its own, which may be missing ---- */

static const char *window_file;
static int picture_mode = PICTURE_FIT, is_full_screen, filter, scanlines, resolution;

static void read_window(void)
{
    FILE *file = window_file ? fopen(window_file, "r") : 0;
    int mode, full;

    if (!file)
        return;
    if (fscanf(file, "picture=%d full=%d", &mode, &full) == 2 && mode >= 0 && mode < PICTURE_MODES) {
        picture_mode = mode;
        is_full_screen = full != 0;
    }
    int f, s, r;
    if (fscanf(file, " filter=%d scanlines=%d resolution=%d", &f, &s, &r) == 3) {
        if (f >= FILTER_NEAREST && f <= FILTER_LINEAR) filter = f;
        if (s >= 0 && s < SCANLINE_MODES) scanlines = s;
        if (r >= 0 && r < DESKTOP_RESOLUTIONS) resolution = r;
    }
    fclose(file);
}

static void change_window(struct WindowInput input, const char *title, int initial)
{
    char text[256];

    if (input.next_filter) filter = (filter + 1) % 2;
    if (input.next_scanlines) scanlines = (scanlines + 1) % SCANLINE_MODES;
    if (input.next_resolution) resolution = resolution % (DESKTOP_RESOLUTIONS - 1) + 1;
    if (input.next_picture)
        picture_mode = (picture_mode + 1) % PICTURE_MODES;
    if (input.other_screen)
        is_full_screen = !is_full_screen;
    window_set_picture(picture_mode);
    window_set_filter(filter);
    window_set_scanlines(scanlines);
    window_set_full_screen(is_full_screen);
    if (!is_full_screen && (initial || input.next_resolution || input.other_screen))
        window_set_resolution(resolution);
    snprintf(text, sizeof text, "%s | F2 %s | F3 %s | F4 Scanlines %s | F5 %s | F11 Fullscreen",
             title, picture_mode_names[picture_mode], filter_names[filter], scanline_names[scanlines],
             is_full_screen ? "DESKTOP" : desktop_resolution_names[resolution]);
    window_title(text);
    if (!input.next_picture && !input.other_screen && !input.next_filter && !input.next_scanlines && !input.next_resolution)
        return;
    FILE *file = window_file ? fopen(window_file, "w") : 0;
    if (file) {
        fprintf(file, "picture=%d full=%d\nfilter=%d scanlines=%d resolution=%d\n", picture_mode, is_full_screen, filter, scanlines, resolution);
        fclose(file);
    }
}

int main(int count, char **words)
{
    enum { SAVE_EVERY = 300 };                /* frames */
    static uint32_t picture[MOST_PIXELS];
    static int16_t sound[2 * MOST_SAMPLES];
    const char *rom_path = count > 1 ? words[1] : "collection.gba";
    const char *shown = "";                   /* title of the window */
    uint8_t *rom = malloc(COLLECTION_SIZE);
    if (!rom) {
        window_complain("Not enough memory to load the collection.");
        return 1;
    }

    if (!read_collection(rom_path, rom) &&
        (count > 1 || !(rom_path = window_ask_for_rom()) || !read_collection(rom_path, rom))) {
        window_complain("This file has the wrong collection size or layout.  Usage: phantasy_star COLLECTION.gba [SAVE.sav]");
        return 1;
    }
    save_files[0].path = count > 2 ? words[2] : with_ending(rom_path, ".sav");
    save_files[1].path = save_files[0].path ? with_ending(save_files[0].path, "_more.sav") : NULL;
    if (!save_files[0].path || !save_files[1].path) {
        window_complain("Not enough memory for save paths.");
        return 1;
    }
    if (!read_saves()) {
        window_complain("Could not read an existing save file or its size is incorrect. No save was changed. Check the save file and its _more.sav companion.");
        return 1;
    }
    if (!window_open())
        return 1;
    window_file = with_ending(save_files[0].path, "_window.txt");
    read_window();
    change_window((struct WindowInput){0}, "Phantasy Star Collection", 1);
    collection_start(rom);
    for (long frame = 1;; frame++) {
        struct WindowInput input = window_input();
        if (input.close || (input.leave && !collection_running_game()))
            break;
        if (input.leave)
            collection_leave_game();
        struct Frame shape = collection_run_frame(input.buttons, picture, sound);
        const char *title = collection_running_game() ? collection_running_game() : "Phantasy Star Collection";
        if (title != shown || input.next_picture || input.other_screen || input.next_filter || input.next_scanlines || input.next_resolution) {
            shown = title;
            change_window(input, title, 0);
        }
        window_show(picture, &shape, sound);
        if (frame % SAVE_EVERY == 0)
            write_saves();
    }
    int saved = write_saves();
    collection_end();
    window_close();
    if (!saved)
        window_complain("Could not confirm all save writes. Check the files before continuing.");
    return saved ? 0 : 1;
}
