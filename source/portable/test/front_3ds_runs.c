/* front_3ds_runs.c - runs front/main_3ds.c on an ordinary computer, where stand_in_3ds/3ds.h takes the place of the console.
 *
 *     front_3ds_runs FRAMES COST KEYS... > report
 *
 * In the present folder there has to be a folder "sdmc:/3ds/phantasy_star" with what belongs on the SD card.
 *     FRAMES    after so many frames somebody presses QUIT on the lower screen; in a game it is not there, then the console ends the program
 *     COST      milliseconds that the console needs for one frame; the clock here is a number, so every run is the same
 *     KEYS      as in keys.h, for example S:8:112; touch=X,Y; home (HOME is pressed)
 *     PSC_ONE_PROCESSOR, PSC_NO_SOUND      in the environment: what the console refuses
 * At the end both screens are written as upper.ppm and lower.ppm.  This shows faults of our file, not whether libctru is used rightly. */
#include <3ds.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gba_memory.h"
#include "keys.h"
#include "second_screen.h"

int console_main(void);
enum { FRAME = 16743 };                       /* microseconds of one picture of the GBA */

static int frames, cost, words_left, frame, was_quit;
static char **words;
static long now;                              /* microseconds */
static u32 held, down;
static touchPosition touched;
static aptHookFn hook;

static void die(const char *why)
{
    fprintf(stderr, "frame %d: %s\n", frame, why);
    exit(1);
}

/* ---- screens: pages of exactly their size, so that the checks of the compiler find every byte beside them ---- */

static struct Screen { u8 *pages[2]; int width, page, is_double, swaps, is_open; } screens[2] = { { .width = 400 }, { .width = 320 } };
static int light = 1;

void gfxInit(GSPGPU_FramebufferFormat top, GSPGPU_FramebufferFormat bottom, bool in_vram)
{
    if (top != GSP_RGB565_OES || bottom != GSP_RGB565_OES || in_vram)
        die("another kind of screen");
    for (int i = 0; i < 2; i++) {
        for (int page = 0; page < 2; page++)
            screens[i].pages[page] = calloc(screens[i].width * 240, 2);
        screens[i].is_open = 1;
    }
}

static void write_screen(const char *name, const struct Screen *s)
{
    const uint16_t *pixels = (const uint16_t *)s->pages[s->page ^ s->is_double];      /* the one that is seen */
    FILE *file = fopen(name, "wb");

    fprintf(file, "P6 %d 240 255\n", s->width);
    for (int y = 0; y < 240; y++)
        for (int x = 0; x < s->width; x++) {
            uint16_t c = pixels[x * 240 + 239 - y];
            fputc((c >> 11) * 255 / 31, file);
            fputc((c >> 5 & 63) * 255 / 63, file);
            fputc((c & 31) * 255 / 31, file);
        }
    fclose(file);
}

void gfxExit(void)
{
    write_screen("upper.ppm", &screens[GFX_TOP]);
    write_screen("lower.ppm", &screens[GFX_BOTTOM]);
    for (int i = 0; i < 2; i++) {
        free(screens[i].pages[0]);
        free(screens[i].pages[1]);
    }
}

void gfxSetScreenFormat(gfxScreen_t screen, GSPGPU_FramebufferFormat format)
{
    if (!screens[screen].is_open || format != GSP_RGB565_OES)
        die("format of a screen");
}

void gfxSetDoubleBuffering(gfxScreen_t screen, bool on)
{
    screens[screen].is_double = on;
}

u8 *gfxGetFramebuffer(gfxScreen_t screen, gfx3dSide_t side, u16 *width, u16 *height)
{
    if (side != GFX_LEFT)
        die("the other side");
    if (width)
        *width = 240;
    if (height)
        *height = screens[screen].width;
    return screens[screen].pages[screens[screen].page];
}

void gfxScreenSwapBuffers(gfxScreen_t screen, bool has_two_sides)
{
    if (has_two_sides)
        die("two sides");
    screens[screen].page ^= screens[screen].is_double;
    screens[screen].swaps++;
}

void gfxFlushBuffers(void) { }
Result gspLcdInit(void) { return 0; }
void gspLcdExit(void) { }
void osSetSpeedupEnable(bool on) { (void)on; }
/* The existing PC test models SD-card loading, not a mounted 3DSX RomFS. */
Result romfsInit(void) { return -1; }

Result GSPGPU_FlushDataCache(const void *address, u32 size)
{
    for (int i = 0; i < 2; i++)
        for (int page = 0; page < 2; page++)
            if (address == screens[i].pages[page] && size == screens[i].width * 480u)
                return 0;
    die("the wrong memory is flushed");
    return -1;
}

Result GSPLCD_PowerOnBacklight(u32 screen)
{
    light = screen == GSPLCD_SCREEN_BOTTOM ? 1 : light;
    return 0;
}

Result GSPLCD_PowerOffBacklight(u32 screen)
{
    light = screen == GSPLCD_SCREEN_BOTTOM ? 0 : light;
    return 0;
}

void *consoleInit(gfxScreen_t screen, void *console)
{
    (void)screen;
    return console;
}

/* ---- sound and time ---- */

static ndspWaveBuf *queue[64];
static int queued, silent_times, sound_is_open;
static long ends;                             /* when the first piece of the queue ends */
static double rate = 1;

static void time_goes_on(long microseconds)
{
    now += microseconds;
    while (queued && ends <= now) {
        queue[0]->status = NDSP_WBUF_DONE;
        memmove(queue, queue + 1, --queued * sizeof *queue);
        if (queued) {
            queue[0]->status = NDSP_WBUF_PLAYING;
            ends += (long)(queue[0]->nsamples * 1e6 / rate);
        } else {
            silent_times++;
        }
    }
}

void svcSleepThread(s64 nanoseconds) { time_goes_on(nanoseconds / 1000); }
void gspWaitForVBlank(void) { time_goes_on(FRAME - now % FRAME); }

Result ndspInit(void)
{
    sound_is_open = !getenv("PSC_NO_SOUND");
    return sound_is_open ? 0 : -1;
}

void ndspExit(void) { queued = sound_is_open = 0; }
void ndspSetOutputMode(int mode) { (void)mode; }
void ndspChnReset(int channel) { (void)channel; }
void ndspChnSetInterp(int channel, int kind) { (void)channel, (void)kind; }
void ndspChnSetRate(int channel, float wanted) { (void)channel, rate = wanted; }
void ndspChnSetFormat(int channel, u16 format) { (void)channel, (void)format; }
void ndspChnSetMix(int channel, float loudness[12]) { (void)channel, (void)loudness; }
Result DSP_FlushDataCache(const void *address, u32 size) { return address && size ? 0 : -1; }
void *linearAlloc(size_t size) { return malloc(size); }

void ndspChnWaveBufAdd(int channel, ndspWaveBuf *buffer)
{
    if (channel || !sound_is_open || !buffer->nsamples)
        die("a piece of sound");
    for (int i = 0; i < queued; i++)
        if (queue[i] == buffer)
            die("the same piece of sound twice");
    if (!queued)
        ends = now + (long)(buffer->nsamples * 1e6 / rate);
    buffer->status = queued ? NDSP_WBUF_QUEUED : NDSP_WBUF_PLAYING;
    queue[queued++] = buffer;
}

/* ---- threads ---- */

struct Thread_tag { pthread_t thread; void (*start)(void *); void *data; };
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;

void LightEvent_Init(LightEvent *event, ResetType type)
{
    event->is_set = 0;
    if (type != RESET_ONESHOT)
        die("another kind of event");
}

void LightEvent_Signal(LightEvent *event)
{
    pthread_mutex_lock(&lock);
    event->is_set = 1;
    pthread_cond_broadcast(&changed);
    pthread_mutex_unlock(&lock);
}

void LightEvent_Wait(LightEvent *event)
{
    pthread_mutex_lock(&lock);
    while (!event->is_set)
        pthread_cond_wait(&changed, &lock);
    event->is_set = 0;
    pthread_mutex_unlock(&lock);
}

static void *start_thread(void *thread)
{
    ((Thread)thread)->start(((Thread)thread)->data);
    return 0;
}

Thread threadCreate(void (*start)(void *), void *data, size_t stack, int priority, int processor, bool detached)
{
    Thread thread = calloc(1, sizeof *thread);

    (void)stack;
    if (detached || processor != 1 || priority < 0x18 || priority > 0x3F)
        die("a thread that the console refuses");
    thread->start = start;
    thread->data = data;
    pthread_create(&thread->thread, 0, start_thread, thread);
    return thread;
}

Result threadJoin(Thread thread, u64 most_time)
{
    (void)most_time;
    return pthread_join(thread->thread, 0);
}

void threadFree(Thread thread) { free(thread); }
Result APT_SetAppCpuTimeLimit(u32 percent) { return getenv("PSC_ONE_PROCESSOR") || percent > 80 ? -1 : 0; }

Result svcGetThreadPriority(s32 *priority, u32 thread)
{
    *priority = thread == CUR_THREAD_HANDLE ? 0x30 : 0;
    return 0;
}

/* ---- the player ---- */

void aptHook(aptHookCookie *cookie, aptHookFn callback, void *data)
{
    (void)data;
    cookie->callback = hook = callback;
}

void aptUnhook(aptHookCookie *cookie)
{
    (void)cookie;
    hook = 0;
}

bool aptMainLoop(void)
{
    static int loops;

    if (!hook && ++loops > 1000)
        die("nobody gets out of here");
    if (was_quit > 3 && hook)
        hook(APTHOOK_ONEXIT, 0);
    return was_quit <= 3;
}

static void touch(int x, int y)
{
    held |= KEY_TOUCH;
    touched.px = x;
    touched.py = y;
}

static void find_button(enum Touched wanted)
{
    static const struct SecondScreen nothing;

    for (int y = 0; y < SECOND_HEIGHT; y++)
        for (int x = 0; x < SECOND_WIDTH; x++)
            if (second_screen_touch(&nothing, x, y) == wanted) {
                touch(x + 2, y + 2);
                return;
            }
    die("no such button on the lower screen");
}

void hidScanInput(void)
{
    static struct Keys keys;
    static int left;
    u32 before = held;

    if (!hook) {                              /* the text at the start waits for START */
        held = before ? 0 : KEY_START;
        down = held;
        return;
    }
    time_goes_on(cost * 1000L);
    held = 0;
    if (++frame > frames) {
        if (++was_quit & 1)
            find_button(TOUCHED_QUIT);
    } else {
        int x, y;
        while (!left && words_left) {
            words_left--;
            if (sscanf(*words, "touch=%d,%d", &x, &y) == 2) {
                touch(x, y);
                words++;
                down = held & ~before;
                return;
            }
            if (!strcmp(*words, "home")) {
                hook(APTHOOK_ONSUSPEND, 0);
                hook(APTHOOK_ONRESTORE, 0);
                words++;
                continue;
            }
            keys = read_keys(*words++);
            left = keys.hold + keys.wait;
        }
        if (left && left-- > keys.wait) {
            static const u32 of_button[10] = { KEY_A, KEY_B, KEY_SELECT, KEY_START, KEY_DRIGHT, KEY_DLEFT, KEY_DUP, KEY_DDOWN, KEY_R, KEY_L };
            for (int i = 0; i < 10; i++)
                held |= keys.buttons >> i & 1 ? of_button[i] : 0;
        }
    }
    down = held & ~before;
}

u32 hidKeysDown(void) { return down; }
u32 hidKeysHeld(void) { return held; }
void hidTouchRead(touchPosition *at) { *at = touched; }

int main(int count, char **arguments)
{
    if (count < 3)
        return 2;
    frames = atoi(arguments[1]);
    cost = atoi(arguments[2]);
    words = arguments + 3;
    words_left = count - 3;
    if (console_main())
        return 1;
    if (!light)
        die("the lower screen stays dark");
    fprintf(stderr, "%s after %d frames in %ld.%03ld seconds, %d pictures, lower screen %d times, sound was empty %d times\n", was_quit > 3 ? "closed" : "QUIT", frame, now / 1000000,
            now / 1000 % 1000, screens[GFX_TOP].swaps, screens[GFX_BOTTOM].swaps, silent_times);
    return 0;
}
