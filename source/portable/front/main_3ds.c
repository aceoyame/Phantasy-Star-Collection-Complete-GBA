/* main_3ds.c - Phantasy Star Collection on the Nintendo 3DS, as a program for the Homebrew Launcher.
 *
 * On the SD card, in the folder 3ds/phantasy_star:
 *     phantasy_star.3dsx     this program
 *     collection.gba         the finished ROM from which it was made
 *     collection.sav         the save file, the same one that an emulator of the GBA uses; collection_more.sav beside it
 *
 * The first processor plays the game.  The second one, if the console gives us some of its time, brings the picture to the upper screen
 * and draws the lower one (second_screen.c).  The loudspeaker is the clock: when it is about to run dry, a picture is left out. */
#include <3ds.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "collection.h"
#include "gba_memory.h"
#include "rom_from_card.h"
#include "scale.h"
#include "second_screen.h"

#define FOLDER "sdmc:/3ds/phantasy_star/"
#define EMBEDDED_ROM "romfs:/collection.gba"
static int embedded_rom_ready;

/* Read by the start code of libctru.  Most memory is for malloc(): the pieces of the ROM.  The rest is for pictures and sound. */
u32 __stacksize__ = 0x40000;
u32 __ctru_linear_heap_size = 6 << 20;

/* ---- the save files ---- */

static struct SaveFile {
    const char *path, *new_path;
    size_t start, size;                       /* its part of the save memory */
} save_files[] = {
    { FOLDER "collection.sav", FOLDER "collection.sav.new", 0, GBA_SAVE_SIZE },
    { FOLDER "collection_more.sav", FOLDER "collection_more.sav.new", GBA_SAVE_SIZE, SAVE_SIZE - GBA_SAVE_SIZE },
};
enum { SAVE_FILES = sizeof save_files / sizeof *save_files };
static uint8_t stored[SAVE_SIZE];             /* what is in the files */

static int read_whole(const char *path, void *data, size_t size)
{
    FILE *file = fopen(path, "rb");
    if (!file)
        return 0;
    int complete = fread(data, 1, size, file) == size && fgetc(file) == EOF;
    fclose(file);
    return complete;
}

static int exists(const char *path)
{
    struct stat about;
    return !stat(path, &about);
}

/* Returns 0 if there is a save file that cannot be read: then the program must not go on and write over it. */
static int read_saves(void)
{
    memset(stored, 0xFF, sizeof stored);
    for (int i = 0; i < SAVE_FILES; i++) {
        const struct SaveFile *file = &save_files[i];
        if (!exists(file->path) && exists(file->new_path))            /* switched off between the two steps of write_saves() */
            rename(file->new_path, file->path);
        if (exists(file->path) && !read_whole(file->path, stored + file->start, file->size))
            return 0;
    }
    memcpy(save_memory, stored, SAVE_SIZE);
    return 1;
}

/* A new file is written completely before the old one goes. */
static int write_saves(void)
{
    static uint8_t check[GBA_SAVE_SIZE];
    int all_saved = 1;

    for (int i = 0; i < SAVE_FILES; i++) {
        const struct SaveFile *save = &save_files[i];
        const uint8_t *now = save_memory + save->start;
        if (!memcmp(stored + save->start, now, save->size))
            continue;
        FILE *file = fopen(save->new_path, "wb");
        int written = file && fwrite(now, 1, save->size, file) == save->size;
        if (file && fclose(file))
            written = 0;
        if (!written || !read_whole(save->new_path, check, save->size) || memcmp(check, now, save->size)) {
            all_saved = 0;
            continue;
        }
        remove(save->path);
        if (rename(save->new_path, save->path))
            all_saved = 0;
        else
            memcpy(stored + save->start, now, save->size);
    }
    return all_saved;
}

/* ---- settings ---- */

static int picture_mode = PICTURE_4_3, filter = FILTER_SHARP, scanlines, resolution;

static void read_settings(void)
{
    FILE *file = fopen(FOLDER "settings.txt", "r");
    int mode;

    if (!file)
        return;
    if (fscanf(file, "picture=%d", &mode) == 1 && mode >= 0 && mode < PICTURE_MODES)
        picture_mode = mode;
    int f, s, r;
    if (fscanf(file, " filter=%d scanlines=%d resolution=%d", &f, &s, &r) == 3) {
        if (f >= 0 && f < FILTER_MODES) filter = f;
        if (s >= 0 && s < SCANLINE_MODES) scanlines = s;
        if (r >= 0 && r < HANDHELD_RESOLUTIONS) resolution = r;
    }
    fclose(file);
}
static void write_settings(void)
{
    FILE *file = fopen(FOLDER "settings.txt", "w");

    if (!file)
        return;
    fprintf(file, "picture=%d\nfilter=%d scanlines=%d resolution=%d\n", picture_mode, filter, scanlines, resolution);
    fclose(file);
}

/* ---- before the game: text on the lower screen ---- */

static void wait_for_button(void)
{
    printf("\n  Press START.\n");
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START)
            break;
        gspWaitForVBlank();
    }
}

static void show_progress(int percent)
{
    printf("\r  %3d %%", percent);
    gfxFlushBuffers();
    gspWaitForVBlank();
}

/* The checksum of 32 MB takes some seconds.  When it was right once, a note says so, with the time and size of that file. */
static int is_right_rom(void)
{
    struct stat about;
    char wanted[64], found[64] = "";
    FILE *note;

    // An embedded image has no SD-card timestamp to cache.
    if (embedded_rom_ready)
        return rom_crc32(show_progress) == collection_expected_crc32();
    if (stat(FOLDER "collection.gba", &about))
        return 0;
    snprintf(wanted, sizeof wanted, "%08lX %ld", (unsigned long)collection_expected_crc32(), (long)about.st_mtime);
    note = fopen(FOLDER "collection.ok", "r");
    if (note) {
        if (!fgets(found, sizeof found, note))
            found[0] = 0;
        fclose(note);
    }
    if (!strcmp(found, wanted))
        return 1;
    printf("  Checking the ROM, only this once\n\n");
    if (rom_crc32(show_progress) != collection_expected_crc32())
        return 0;
    note = fopen(FOLDER "collection.ok", "w");
    if (note) {
        fputs(wanted, note);
        fclose(note);
    }
    return 1;
}

static int prepare(void)
{
    printf("\n  PHANTASY STAR COLLECTION\n\n");
    mkdir("sdmc:/3ds", 0777);
    mkdir(FOLDER, 0777);
    embedded_rom_ready = R_SUCCEEDED(romfsInit()) && rom_open(EMBEDDED_ROM);
    if (!embedded_rom_ready && !rom_open(FOLDER "collection.gba")) {
        printf("  Put the ROM of the collection here,\n  32 MB, as\n\n  /3ds/phantasy_star/collection.gba\n");
        return 0;
    }
    if (!is_right_rom()) {
        printf("\n\n  collection.gba is not the ROM from\n  which this program was made.  Its\n  CRC32 has to be %08lX.\n",
               (unsigned long)collection_expected_crc32());
        return 0;
    }
    if (!read_saves()) {
        printf("\n  A save file cannot be read or has the\n  wrong size.  Nothing was changed.\n");
        return 0;
    }
    read_settings();
    return 1;
}

/* ---- sound ---- */

enum { BUFFERS = 8, ENOUGH = 4 };             /* pieces of one frame each; so many wait for the loudspeaker */
static ndspWaveBuf buffers[BUFFERS];
static int next_buffer, has_sound;

static void open_sound(void)
{
    float loudness[12] = { 1, 1 };

    if (R_FAILED(ndspInit()))                 /* without the file dspfirm.cdc there is none */
        return;
    int16_t *memory = linearAlloc(BUFFERS * MOST_SAMPLES * 4);
    if (!memory) {
        ndspExit();
        return;
    }
    memset(memory, 0, BUFFERS * MOST_SAMPLES * 4);
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnReset(0);
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
    ndspChnSetRate(0, SAMPLES_PER_SECOND);
    ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16);
    ndspChnSetMix(0, loudness);
    for (int i = 0; i < BUFFERS; i++) {
        buffers[i].data_vaddr = memory + i * MOST_SAMPLES * 2;
        buffers[i].status = NDSP_WBUF_DONE;
    }
    has_sound = 1;
}

static int waiting_buffers(void)
{
    int count = 0;

    for (int i = 0; i < BUFFERS; i++)
        count += buffers[i].status == NDSP_WBUF_QUEUED || buffers[i].status == NDSP_WBUF_PLAYING;
    return count;
}

static void put_sound(const int16_t *sound, int samples)
{
    ndspWaveBuf *buffer = &buffers[next_buffer];

    if (!has_sound || !samples || buffer->status == NDSP_WBUF_QUEUED || buffer->status == NDSP_WBUF_PLAYING)
        return;
    memcpy((void *)buffer->data_vaddr, sound, samples * 4);
    DSP_FlushDataCache(buffer->data_vaddr, samples * 4);
    buffer->nsamples = samples;
    ndspChnWaveBufAdd(0, buffer);
    next_buffer = (next_buffer + 1) % BUFFERS;
}

/* Waits until the next frame is due.  Returns 1 if we are late. */
static int wait_for_frame(void)
{
    if (!has_sound) {
        gspWaitForVBlank();
        return 0;
    }
    for (int tries = 0; waiting_buffers() >= ENOUGH && tries < 100; tries++)          /* longer only if the sound stands still */
        svcSleepThread(1000000);              /* a millisecond */
    return waiting_buffers() < 2;
}

/* ---- the screens, on the second processor if possible ---- */

static uint32_t pictures[2][MOST_PIXELS];     /* one is shown while the other one is drawn */
static struct Job {
    const uint32_t *picture;
    struct Frame shape;
    int mode, filter, scanlines, resolution, has_new_second;                 /* the lower screen changes rarely */
    struct SecondScreen second;
} job;
static LightEvent job_is_there, job_is_done;
static Thread painter;
static volatile int painter_ends;

static void paint(void)
{
    static struct Scaler scaler;
    static int must_clear;
    static uint16_t second[SECOND_WIDTH * SECOND_HEIGHT];
    uint16_t *screen = (uint16_t *)gfxGetFramebuffer(GFX_TOP, GFX_LEFT, 0, 0);

    if (scaler_prepare_display(&scaler, 400, 240, job.shape.width, job.shape.height, job.mode, job.filter, job.scanlines, job.resolution))
        must_clear = 2;                       /* both pages */
    if (must_clear) {
        memset(screen, 0, 400 * 240 * sizeof *screen);
        must_clear--;
    }
    scaler_draw(&scaler, job.picture, screen, 0, scaler.width);
    GSPGPU_FlushDataCache(screen, 400 * 240 * sizeof *screen);
    gfxScreenSwapBuffers(GFX_TOP, false);
    if (!job.has_new_second)
        return;
    second_screen_draw(&job.second, second);
    screen = (uint16_t *)gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, 0, 0);
    for (int x = 0; x < SECOND_WIDTH; x++)
        for (int y = 0; y < SECOND_HEIGHT; y++)
            screen[x * SECOND_HEIGHT + SECOND_HEIGHT - 1 - y] = second[y * SECOND_WIDTH + x];
    GSPGPU_FlushDataCache(screen, SECOND_WIDTH * SECOND_HEIGHT * sizeof *screen);
    gfxScreenSwapBuffers(GFX_BOTTOM, false);
}

static void paint_again_and_again(void *nothing)
{
    (void)nothing;
    for (;;) {
        LightEvent_Wait(&job_is_there);
        if (painter_ends)
            return;
        paint();
        LightEvent_Signal(&job_is_done);
    }
}

static void open_screens(void)
{
    enum { STACK = 0x8000, SHARE = 80 };      /* percent of the second processor that we would like */
    s32 priority = 0x30;

    gfxSetScreenFormat(GFX_TOP, GSP_RGB565_OES);
    gfxSetScreenFormat(GFX_BOTTOM, GSP_RGB565_OES);
    gfxSetDoubleBuffering(GFX_TOP, true);
    gfxSetDoubleBuffering(GFX_BOTTOM, true);
    LightEvent_Init(&job_is_there, RESET_ONESHOT);
    LightEvent_Init(&job_is_done, RESET_ONESHOT);
    LightEvent_Signal(&job_is_done);
    svcGetThreadPriority(&priority, CUR_THREAD_HANDLE);
    if (R_SUCCEEDED(APT_SetAppCpuTimeLimit(SHARE)))
        painter = threadCreate(paint_again_and_again, 0, STACK, priority - 1, 1, false);
}

static void close_screens(void)
{
    if (!painter)
        return;
    LightEvent_Wait(&job_is_done);
    painter_ends = 1;
    LightEvent_Signal(&job_is_there);
    threadJoin(painter, U64_MAX);
    threadFree(painter);
}

static void give_job(const uint32_t *picture, struct Frame shape, const struct SecondScreen *second)
{
    if (painter)
        LightEvent_Wait(&job_is_done);
    job.picture = picture;
    job.shape = shape;
    job.mode = picture_mode;
    job.filter = filter;
    job.scanlines = scanlines;
    job.resolution = resolution;
    job.has_new_second = second != 0;
    if (second)
        job.second = *second;
    if (painter)
        LightEvent_Signal(&job_is_there);
    else
        paint();
}

/* ---- the lower screen ---- */

static struct SecondScreen second;
static int has_light = 1, display_open;

static void set_light(int on)
{
    has_light = on;
    if (on)
        GSPLCD_PowerOnBacklight(GSPLCD_SCREEN_BOTTOM);
    else
        GSPLCD_PowerOffBacklight(GSPLCD_SCREEN_BOTTOM);
}

/* Now and then: is there anything new to show?  Called only for frames with a picture, so nobody can count on a certain number. */
static const struct SecondScreen *look_at_game(long frame, int is_saved)
{
    enum { LOOK_EVERY = 8, BLINK_EVERY = 32 };
    static struct SecondScreen before;
    static long next_look;

    if (frame < next_look || !has_light)
        return 0;
    next_look = frame + LOOK_EVERY;
    collection_live(&second.live);
    second.title = collection_running_game();
    second.picture_mode = picture_mode_names[picture_mode];
    second.show_display = display_open;
    second.filter_name = filter_names[filter];
    second.scanline_name = scanline_names[scanlines];
    second.resolution_name = handheld_resolution_names[resolution];
    second.blink = second.live.has_map ? frame / BLINK_EVERY % 2 == 0 : 0;
    second.message = !is_saved ? "THE SAVE FILE CANNOT BE WRITTEN" : rom_failed ? "THE ROM CANNOT BE READ" : has_sound || second.live.game ? 0 :
                     "NO SOUND: DSPFIRM.CDC IS MISSING";
    if (!memcmp(&before, &second, sizeof before))
        return 0;
    before = second;
    return &second;
}

/* Returns 1 if the player wants to leave. */
static int read_touch(void)
{
    touchPosition at;

    if (!(hidKeysDown() & KEY_TOUCH))
        return 0;
    if (!has_light) {
        set_light(1);
        return 0;
    }
    hidTouchRead(&at);
    switch (second_screen_touch(&second, at.px, at.py)) {
    case TOUCHED_PICTURE:
        display_open = !display_open;
        break;
    case TOUCHED_SCALE:
        picture_mode = (picture_mode + 1) % PICTURE_MODES;
        write_settings();
        break;
    case TOUCHED_FILTER:
        filter = (filter + 1) % FILTER_MODES;
        write_settings();
        break;
    case TOUCHED_SCANLINES:
        scanlines = (scanlines + 1) % SCANLINE_MODES;
        write_settings();
        break;
    case TOUCHED_RESOLUTION:
        resolution = (resolution + 1) % HANDHELD_RESOLUTIONS;
        write_settings();
        break;
    case TOUCHED_LIGHT:
        set_light(0);
        break;
    case TOUCHED_QUIT:
        return 1;
    case TOUCHED_NOTHING:
        break;
    }
    return 0;
}

static unsigned read_buttons(void)
{
    static const struct { u32 key; unsigned button; } keys[] = {
        { KEY_A, K_A }, { KEY_B, K_B }, { KEY_SELECT, K_SELECT }, { KEY_START, K_START }, { KEY_RIGHT, K_RIGHT }, { KEY_LEFT, K_LEFT },
        { KEY_UP, K_UP }, { KEY_DOWN, K_DOWN }, { KEY_R, K_R }, { KEY_L, K_L },           /* the directions: the cross and the pad */
        { KEY_X, K_R }, { KEY_Y, K_L },
    };
    u32 held = hidKeysHeld();
    unsigned buttons = 0;

    for (unsigned i = 0; i < sizeof keys / sizeof *keys; i++)
        if (held & keys[i].key)
            buttons |= keys[i].button;
    return buttons;
}

/* The console goes to sleep, or HOME was pressed. */
static void before_break(APT_HookType kind, void *nothing)
{
    (void)nothing;
    if (kind == APTHOOK_ONSUSPEND || kind == APTHOOK_ONSLEEP || kind == APTHOOK_ONEXIT)
        write_saves();
}

static void play(void)
{
    enum { SAVE_EVERY = 300, MOST_LEFT_OUT = 3 };         /* frames */
    static int16_t sound[2 * MOST_SAMPLES];
    static aptHookCookie cookie;
    int page = 0, left_out = 0, is_saved = 1;

    aptHook(&cookie, before_break, 0);
    collection_start_from(rom_read);
    for (long frame = 0; aptMainLoop(); frame++) {
        hidScanInput();
        if (read_touch())
            break;
        int is_late = wait_for_frame() && left_out < MOST_LEFT_OUT;
        uint32_t *picture = is_late ? 0 : pictures[page];         /* the painter may still look at the other one */
        struct Frame shape = collection_run_frame(read_buttons(), picture, sound);
        put_sound(sound, shape.samples);
        left_out = is_late ? left_out + 1 : 0;
        if (picture) {
            give_job(picture, shape, look_at_game(frame, is_saved));
            page ^= 1;
        }
        if (frame % SAVE_EVERY == SAVE_EVERY - 1)
            is_saved = write_saves();
    }
    collection_end();
    write_saves();
    aptUnhook(&cookie);
}

int main(void)
{
    osSetSpeedupEnable(true);                 /* the new models have a faster processor */
    gfxInit(GSP_RGB565_OES, GSP_RGB565_OES, false);
    gspLcdInit();
    consoleInit(GFX_BOTTOM, 0);
    if (prepare()) {
        open_sound();
        open_screens();
        play();
        close_screens();
        if (!has_light)
            set_light(1);
        if (has_sound)
            ndspExit();
    } else {
        wait_for_button();
    }
    rom_close();
    gspLcdExit();
    gfxExit();
    return 0;
}
