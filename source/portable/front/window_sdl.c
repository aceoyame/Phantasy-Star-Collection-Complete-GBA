/* window_sdl.c - window.h with the library SDL2 (libsdl.org), which exists for nearly every computer and telephone.
 *
 * Arrows; X = A, Z = B, Enter = START, Backspace = SELECT, A = L, S = R; F2 = scaling, F3 = filtering, F4 = scanlines, F5 = window resolution, F11 = full screen. */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include "gba_memory.h"                       /* names of the buttons */
#include "scale.h"
#include "window.h"

enum { FIRST_WIDTH = 960, FIRST_HEIGHT = 720 };           /* of the window */

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static int texture_width, texture_height, picture_mode = PICTURE_FIT;
static int filter_mode, scanline_mode;
static SDL_AudioDeviceID audio;
static double next_frame;                     /* when it is due, in milliseconds */
static long frames_left = -1;                 /* environment variable FRAMES, for tests: closes the window after so many frames */

void window_complain(const char *text)
{
    fprintf(stderr, "%s\n", text);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Phantasy Star Collection", text, window);
}

const char *window_ask_for_rom(void)
{
    return 0;                                 /* SDL2 cannot ask for a file */
}

static int failed(void)
{
    window_complain(SDL_GetError());
    return 0;
}

int window_open(void)
{
    SDL_AudioSpec wanted = { 0 }, got;

    if (getenv("FRAMES"))
        frames_left = atol(getenv("FRAMES"));
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO))
        return failed();
    window = SDL_CreateWindow("", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, FIRST_WIDTH, FIRST_HEIGHT, SDL_WINDOW_RESIZABLE);
    if (!window)
        return failed();
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_PRESENTVSYNC);
    if (!renderer)
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer)
        return failed();
    wanted.freq = SAMPLES_PER_SECOND;
    wanted.format = AUDIO_S16SYS;
    wanted.channels = 2;
    wanted.samples = 1024;
    audio = SDL_OpenAudioDevice(0, 0, &wanted, &got, 0);
    if (audio)
        SDL_PauseAudioDevice(audio, 0);
    else
        fprintf(stderr, "no sound: %s\n", SDL_GetError());
    next_frame = SDL_GetTicks();
    return 1;
}

void window_close(void)
{
    SDL_Quit();
}

void window_title(const char *title)
{
    SDL_SetWindowTitle(window, title);
}

struct WindowInput window_input(void)
{
    static const struct {
        int key;
        unsigned button;
    } keys[] = { { SDL_SCANCODE_X, K_A }, { SDL_SCANCODE_Z, K_B }, { SDL_SCANCODE_RETURN, K_START }, { SDL_SCANCODE_BACKSPACE, K_SELECT },
                 { SDL_SCANCODE_A, K_L }, { SDL_SCANCODE_S, K_R }, { SDL_SCANCODE_RIGHT, K_RIGHT }, { SDL_SCANCODE_LEFT, K_LEFT },
                 { SDL_SCANCODE_UP, K_UP }, { SDL_SCANCODE_DOWN, K_DOWN } };
    struct WindowInput input = { 0 };
    SDL_Event event;

    while (SDL_PollEvent(&event)) {
        input.close |= event.type == SDL_QUIT;
        input.leave |= event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE;
        input.next_picture |= event.type == SDL_KEYDOWN && !event.key.repeat && event.key.keysym.sym == SDLK_F2;
        input.next_filter |= event.type == SDL_KEYDOWN && !event.key.repeat && event.key.keysym.sym == SDLK_F3;
        input.next_scanlines |= event.type == SDL_KEYDOWN && !event.key.repeat && event.key.keysym.sym == SDLK_F4;
        input.next_resolution |= event.type == SDL_KEYDOWN && !event.key.repeat && event.key.keysym.sym == SDLK_F5;
        input.other_screen |= event.type == SDL_KEYDOWN && !event.key.repeat && event.key.keysym.sym == SDLK_F11;
        for (unsigned i = 0; i < sizeof keys / sizeof *keys; i++)          /* perhaps it is released again already */
            if (event.type == SDL_KEYDOWN && (int)event.key.keysym.scancode == keys[i].key)
                input.buttons |= keys[i].button;
    }
    input.close |= frames_left == 0;
    const Uint8 *pressed = SDL_GetKeyboardState(0);
    for (unsigned i = 0; i < sizeof keys / sizeof *keys; i++)
        if (pressed[keys[i].key])
            input.buttons |= keys[i].button;
    return input;
}

void window_set_picture(int mode)
{
    picture_mode = mode;
}

void window_set_filter(int mode)
{
    filter_mode = mode;
    if (texture) SDL_SetTextureScaleMode(texture, mode == FILTER_LINEAR ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
}
void window_set_scanlines(int mode) { scanline_mode = mode; }
void window_set_resolution(int mode)
{
    int w, h;
    desktop_resolution(mode, &w, &h);
    if (w && h) SDL_SetWindowSize(window, w, h);
}
void window_set_full_screen(int on)
{
    SDL_SetWindowFullscreen(window, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

static void show_picture(const uint32_t *picture, int width, int height)
{
    int wide, high;
    SDL_Rect place;

    if (!texture || width != texture_width || height != texture_height) {
        if (texture)
            SDL_DestroyTexture(texture);
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_BGR888, SDL_TEXTUREACCESS_STREAMING, width, height);
        if (!texture) return;
        window_set_filter(filter_mode);
        texture_width = width;
        texture_height = height;
    }
    SDL_UpdateTexture(texture, 0, picture, width * 4);
    SDL_RenderClear(renderer);
    SDL_GetRendererOutputSize(renderer, &wide, &high);
    picture_place(wide, high, width, height, picture_mode, &place.x, &place.y, &place.w, &place.h);
    SDL_RenderCopy(renderer, texture, 0, &place);
    if (scanline_mode) {
        SDL_Rect lines[128];
        int n = 0;
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, scanline_alpha(scanline_mode, 1));
        for (int y = 1; y < place.h; y += 2) {
            lines[n++] = (SDL_Rect){place.x, place.y + y, place.w, 1};
            if (n == 128) { SDL_RenderFillRects(renderer, lines, n); n = 0; }
        }
        if (n) SDL_RenderFillRects(renderer, lines, n);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    }
    SDL_RenderPresent(renderer);
}

static void wait_for_next_frame(double time)
{
    double now;

    next_frame += time;
    now = SDL_GetTicks();
    if (next_frame > now)
        SDL_Delay((Uint32)(next_frame - now));
    else if (now - next_frame > 200)          /* the computer is too slow, or the window was asleep */
        next_frame = now;
    if (frames_left > 0)
        frames_left--;
}

enum { SAMPLE = 4, CUSHION = SAMPLES_PER_SECOND / 15, LONGEST_QUEUE = SAMPLES_PER_SECOND / 4 };

/* Returns how many samples were waiting before these. */
static int play(const int16_t *sound, int samples)
{
    static const int16_t silence[2 * CUSHION];

    if (!audio)
        return CUSHION;
    int waiting = SDL_GetQueuedAudioSize(audio) / SAMPLE;
    if (waiting == 0)                         /* a little silence first, so that a late frame does not make a gap */
        SDL_QueueAudio(audio, silence, sizeof silence);
    if (waiting < LONGEST_QUEUE)
        SDL_QueueAudio(audio, sound, samples * SAMPLE);
    return waiting;
}

void window_show(const uint32_t *picture, const struct Frame *frame, const int16_t *sound)
{
    int waiting = play(sound, frame->samples);

    show_picture(picture, frame->width, frame->height);
    wait_for_next_frame(time_of_picture(waiting, CUSHION));
}
