/* window_windows.c - window.h with nothing but Windows itself: no other library is needed.
 *
 * Arrows; X = A, Z = B, Enter = START, Backspace = SELECT, A = L, S = R; F2 = scaling, F3 = filtering, F4 = scanlines, F5 = window resolution, F11 = full screen. */
#include <windows.h>
#include <commdlg.h>
#include <mmsystem.h>
#include "gba_memory.h"                       /* names of the buttons */
#include "scale.h"
#include "window.h"

enum { FIRST_WIDTH = 960, FIRST_HEIGHT = 672 };           /* of the picture in the window */

static HWND window;
static unsigned held;                         /* buttons of the GBA */
static unsigned tapped;                       /* pressed since the last window_input(), perhaps released again already */
static int leave, closed, next_picture, other_screen, next_filter, next_scanlines, next_resolution;     /* since the last window_input() */

/* ---- messages from Windows -------------------------------------------------------------------------------------------------------- */

static unsigned button_of_key(WPARAM key)
{
    switch (key) {
    case 'X': return K_A;
    case 'Z': return K_B;
    case 'A': return K_L;
    case 'S': return K_R;
    case VK_RETURN: return K_START;
    case VK_BACK: return K_SELECT;
    case VK_UP: return K_UP;
    case VK_DOWN: return K_DOWN;
    case VK_LEFT: return K_LEFT;
    case VK_RIGHT: return K_RIGHT;
    default: return 0;
    }
}

static LRESULT CALLBACK on_message(HWND handle, UINT message, WPARAM wide, LPARAM longer)
{
    switch (message) {
    case WM_KEYDOWN:
        held |= button_of_key(wide);
        tapped |= button_of_key(wide);
        leave |= wide == VK_ESCAPE;
        if (!(longer >> 30 & 1)) {            /* not when the key repeats itself */
            next_picture |= wide == VK_F2;
            next_filter |= wide == VK_F3;
            next_scanlines |= wide == VK_F4;
            next_resolution |= wide == VK_F5;
            other_screen |= wide == VK_F11;
        }
        return 0;
    case WM_KEYUP:
        held &= ~button_of_key(wide);
        return 0;
    case WM_KILLFOCUS:                        /* the keys are released somewhere else */
        held = tapped = 0;
        return 0;
    case WM_CLOSE:
        closed = 1;
        return 0;
    }
    return DefWindowProcA(handle, message, wide, longer);
}

struct WindowInput window_input(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    struct WindowInput input = { held | tapped, leave, closed, next_picture, other_screen, next_filter, next_scanlines, next_resolution };
    tapped = 0;
    leave = next_picture = other_screen = next_filter = next_scanlines = next_resolution = 0;
    return input;
}

/* ---- sound: a ring of buffers, one for each frame ----------------------------------------------------------------------------------- */

enum { BUFFERS = 10, CUSHION = 4 };

static HWAVEOUT speaker;
static WAVEHDR header[BUFFERS];
static int16_t samples[BUFFERS][2 * MOST_SAMPLES];
static int next_buffer;

static void open_speaker(void)
{
    WAVEFORMATEX format = { WAVE_FORMAT_PCM, 2, SAMPLES_PER_SECOND, SAMPLES_PER_SECOND * 4, 4, 16, 0 };

    if (waveOutOpen(&speaker, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
        speaker = 0;                          /* then without sound */
}

static int is_waiting(const WAVEHDR *h)
{
    return (h->dwFlags & WHDR_PREPARED) && !(h->dwFlags & WHDR_DONE);
}

static void fill_buffer(const int16_t *sound, int count)
{
    WAVEHDR *h = &header[next_buffer];

    if (is_waiting(h))
        return;                               /* all are waiting: the computer is ahead of the loudspeaker */
    if (h->dwFlags & WHDR_PREPARED)
        waveOutUnprepareHeader(speaker, h, sizeof *h);
    memcpy(samples[next_buffer], sound, count * 4);
    memset(h, 0, sizeof *h);
    h->lpData = (char *)samples[next_buffer];
    h->dwBufferLength = count * 4;
    waveOutPrepareHeader(speaker, h, sizeof *h);
    waveOutWrite(speaker, h, sizeof *h);
    next_buffer = (next_buffer + 1) % BUFFERS;
}

/* Returns how many frames were waiting before this one. */
static int play(const int16_t *sound, int count)
{
    static const int16_t silence[2 * MOST_SAMPLES];
    int waiting = 0;

    if (!speaker || !count)
        return CUSHION;
    for (int i = 0; i < BUFFERS; i++)
        waiting += is_waiting(&header[i]);
    if (!waiting)                             /* a little silence first, so that a late frame does not make a gap */
        for (int i = 0; i < CUSHION; i++)
            fill_buffer(silence, count);
    fill_buffer(sound, count);
    return waiting;
}

/* ---- picture ----------------------------------------------------------------------------------------------------------------------------- */

static int picture_mode = PICTURE_FIT, filter_mode, scanline_mode;
static HDC stripes_dc;
static HBITMAP stripes_bitmap;
static HGDIOBJ stripes_original;
static int stripes_height, stripes_strength;

static void free_stripes(void)
{
    if (stripes_dc) {
        SelectObject(stripes_dc, stripes_original);
        DeleteObject(stripes_bitmap);
        DeleteDC(stripes_dc);
    }
    stripes_dc = 0;
    stripes_bitmap = 0;
}

static void draw_stripes(HDC dc, int x, int y, int w, int h)
{
    if (!scanline_mode || w <= 0 || h <= 0) return;
    if (!stripes_dc || stripes_height != h || stripes_strength != scanline_mode) {
        free_stripes();
        BITMAPINFO info = { .bmiHeader = { .biSize = sizeof(BITMAPINFOHEADER), .biWidth = 1, .biHeight = -h,
                                          .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB } };
        uint32_t *pixels;
        stripes_dc = CreateCompatibleDC(dc);
        if (!stripes_dc) return;
        stripes_bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, (void **)&pixels, 0, 0);
        if (!stripes_bitmap) { DeleteDC(stripes_dc); stripes_dc = 0; return; }
        stripes_original = SelectObject(stripes_dc, stripes_bitmap);
        for (int i = 0; i < h; i++) pixels[i] = scanline_alpha(scanline_mode, i) << 24;
        stripes_height = h;
        stripes_strength = scanline_mode;
    }
    BLENDFUNCTION blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    AlphaBlend(dc, x, y, w, h, stripes_dc, 0, 0, 1, h, blend);
}

void window_set_filter(int mode) { filter_mode = mode; }
void window_set_scanlines(int mode) { scanline_mode = mode; }
void window_set_resolution(int mode)
{
    int w, h;
    desktop_resolution(mode, &w, &h);
    if (!w || !h) return;
    RECT size = {0, 0, w, h};
    AdjustWindowRect(&size, (DWORD)GetWindowLongPtrA(window, GWL_STYLE), FALSE);
    SetWindowPos(window, 0, 0, 0, size.right - size.left, size.bottom - size.top, SWP_NOMOVE | SWP_NOZORDER);
}

void window_set_picture(int mode)
{
    picture_mode = mode;
}

void window_set_full_screen(int on)
{
    static WINDOWPLACEMENT before = { .length = sizeof before };
    MONITORINFO monitor = { .cbSize = sizeof monitor };
    LONG_PTR style = GetWindowLongPtrA(window, GWL_STYLE);

    if (on == !(style & WS_OVERLAPPEDWINDOW))
        return;
    if (on && GetWindowPlacement(window, &before) && GetMonitorInfoA(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor)) {
        const RECT *all = &monitor.rcMonitor;
        SetWindowLongPtrA(window, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
        SetWindowPos(window, HWND_TOP, all->left, all->top, all->right - all->left, all->bottom - all->top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    } else if (!on) {
        SetWindowLongPtrA(window, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(window, &before);
        SetWindowPos(window, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
}

static void show_picture(const uint32_t *picture, int width, int height)
{
    struct {
        BITMAPINFOHEADER header;
        DWORD red, green, blue;
    } info = { { sizeof info.header, width, -height, 1, 32, BI_BITFIELDS, 0, 0, 0, 0, 0 }, 0xFF, 0xFF00, 0xFF0000 };
    HDC dc = GetDC(window);
    RECT area;

    GetClientRect(window, &area);
    int wide = area.right, high = area.bottom, shown_width, shown_height, left, top;
    picture_place(wide, high, width, height, picture_mode, &left, &top, &shown_width, &shown_height);
    PatBlt(dc, 0, 0, left, high, BLACKNESS);
    PatBlt(dc, left + shown_width, 0, wide - left - shown_width, high, BLACKNESS);
    PatBlt(dc, left, 0, shown_width, top, BLACKNESS);
    PatBlt(dc, left, top + shown_height, shown_width, high - top - shown_height, BLACKNESS);
    SetStretchBltMode(dc, filter_mode == FILTER_LINEAR ? HALFTONE : COLORONCOLOR);
    if (filter_mode == FILTER_LINEAR) SetBrushOrgEx(dc, 0, 0, 0);
    StretchDIBits(dc, left, top, shown_width, shown_height, 0, 0, width, height, picture, (BITMAPINFO *)&info, DIB_RGB_COLORS, SRCCOPY);
    draw_stripes(dc, left, top, shown_width, shown_height);
    ReleaseDC(window, dc);
}

/* ---- time ----------------------------------------------------------------------------------------------------------------------------------- */

static double milliseconds(void)
{
    LARGE_INTEGER count, per_second;

    QueryPerformanceCounter(&count);
    QueryPerformanceFrequency(&per_second);
    return 1000.0 * count.QuadPart / per_second.QuadPart;
}

static void wait_for_next_frame(double time)
{
    static double next;
    double now = milliseconds();

    next += time;
    if (now - next > 200)                     /* the beginning; or the window was moved, or the computer is too slow */
        next = now;
    if (next > now)
        Sleep((DWORD)(next - now));
}

void window_show(const uint32_t *picture, const struct Frame *frame, const int16_t *sound)
{
    int waiting = play(sound, frame->samples);

    show_picture(picture, frame->width, frame->height);
    wait_for_next_frame(time_of_picture(waiting * frame->samples, CUSHION * frame->samples));
}

/* ---- the window ----------------------------------------------------------------------------------------------------------------------------- */

int window_open(void)
{
    WNDCLASSA kind = { .lpfnWndProc = on_message, .hInstance = GetModuleHandleA(0), .lpszClassName = "phantasy_star",
                       .hCursor = LoadCursorA(0, (LPCSTR)IDC_ARROW), .hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH) };
    RECT area = { 0, 0, FIRST_WIDTH, FIRST_HEIGHT };

    SetProcessDPIAware();
    timeBeginPeriod(1);                       /* Sleep() to the millisecond */
    AdjustWindowRect(&area, WS_OVERLAPPEDWINDOW, FALSE);
    if (RegisterClassA(&kind))
        window = CreateWindowA(kind.lpszClassName, "", WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT,
                               area.right - area.left, area.bottom - area.top, 0, 0, kind.hInstance, 0);
    if (!window)
        window_complain("Windows does not open a window.");
    open_speaker();
    return window != 0;
}

void window_close(void)
{
    if (speaker) {
        waveOutReset(speaker);
        waveOutClose(speaker);
    }
    free_stripes();
    DestroyWindow(window);
    timeEndPeriod(1);
}

void window_title(const char *title)
{
    SetWindowTextA(window, title);
}

void window_complain(const char *text)
{
    MessageBoxA(window, text, "Phantasy Star Collection", MB_OK | MB_ICONERROR);
}

const char *window_ask_for_rom(void)
{
    static char path[MAX_PATH];
    OPENFILENAMEA question = { .lStructSize = sizeof question, .lpstrFilter = "Collection ROM (*.gba)\0*.gba\0", .lpstrFile = path,
                               .nMaxFile = sizeof path, .lpstrTitle = "Where is the ROM of the Phantasy Star Collection?",
                               .Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR };

    return GetOpenFileNameA(&question) ? path : 0;
}
