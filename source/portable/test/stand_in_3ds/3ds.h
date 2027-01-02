/* 3ds.h - a stand-in for the header of libctru, for test/front_3ds_runs.c: as much as front/main_3ds.c uses, on an ordinary computer.
 * What the functions do is in front_3ds_runs.c. */
#ifndef STAND_IN_3DS_H
#define STAND_IN_3DS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int32_t s32;
typedef int64_t s64;
typedef int32_t Result;
#define R_FAILED(result) ((result) < 0)
#define R_SUCCEEDED(result) ((result) >= 0)
#define U64_MAX UINT64_MAX
enum { CUR_THREAD_HANDLE = 0xFFFF8000 };

/* screens */
typedef enum { GFX_TOP, GFX_BOTTOM } gfxScreen_t;
typedef enum { GFX_LEFT, GFX_RIGHT } gfx3dSide_t;
typedef enum { GSP_RGBA8_OES, GSP_BGR8_OES, GSP_RGB565_OES } GSPGPU_FramebufferFormat;
enum { GSPLCD_SCREEN_TOP = 1, GSPLCD_SCREEN_BOTTOM = 2 };
void gfxInit(GSPGPU_FramebufferFormat top, GSPGPU_FramebufferFormat bottom, bool in_vram);
void gfxExit(void);
void gfxSetScreenFormat(gfxScreen_t screen, GSPGPU_FramebufferFormat format);
void gfxSetDoubleBuffering(gfxScreen_t screen, bool on);
u8 *gfxGetFramebuffer(gfxScreen_t screen, gfx3dSide_t side, u16 *width, u16 *height);
void gfxScreenSwapBuffers(gfxScreen_t screen, bool has_two_sides);
void gfxFlushBuffers(void);
Result GSPGPU_FlushDataCache(const void *address, u32 size);
Result gspLcdInit(void);
void gspLcdExit(void);
Result GSPLCD_PowerOnBacklight(u32 screen);
Result GSPLCD_PowerOffBacklight(u32 screen);
void gspWaitForVBlank(void);
void *consoleInit(gfxScreen_t screen, void *console);

/* buttons */
enum {
    KEY_A = 1 << 0, KEY_B = 1 << 1, KEY_SELECT = 1 << 2, KEY_START = 1 << 3, KEY_DRIGHT = 1 << 4, KEY_DLEFT = 1 << 5, KEY_DUP = 1 << 6,
    KEY_DDOWN = 1 << 7, KEY_R = 1 << 8, KEY_L = 1 << 9, KEY_X = 1 << 10, KEY_Y = 1 << 11, KEY_TOUCH = 1 << 20,
    KEY_RIGHT = KEY_DRIGHT | 1 << 28, KEY_LEFT = KEY_DLEFT | 1 << 29, KEY_UP = KEY_DUP | 1 << 30, KEY_DOWN = KEY_DDOWN | (int)0x80000000
};
typedef struct { u16 px, py; } touchPosition;
void hidScanInput(void);
u32 hidKeysDown(void);
u32 hidKeysHeld(void);
void hidTouchRead(touchPosition *at);

/* the system */
typedef enum { APTHOOK_ONSUSPEND, APTHOOK_ONRESTORE, APTHOOK_ONSLEEP, APTHOOK_ONWAKEUP, APTHOOK_ONEXIT } APT_HookType;
typedef void (*aptHookFn)(APT_HookType kind, void *data);
typedef struct { aptHookFn callback; } aptHookCookie;
bool aptMainLoop(void);
void aptHook(aptHookCookie *cookie, aptHookFn callback, void *data);
void aptUnhook(aptHookCookie *cookie);
Result APT_SetAppCpuTimeLimit(u32 percent);
void osSetSpeedupEnable(bool on);
Result romfsInit(void);

/* threads */
typedef enum { RESET_ONESHOT, RESET_STICKY } ResetType;
typedef struct { int is_set; } LightEvent;
typedef struct Thread_tag *Thread;
void LightEvent_Init(LightEvent *event, ResetType type);
void LightEvent_Signal(LightEvent *event);
void LightEvent_Wait(LightEvent *event);
Thread threadCreate(void (*start)(void *), void *data, size_t stack, int priority, int processor, bool detached);
Result threadJoin(Thread thread, u64 most_time);
void threadFree(Thread thread);
Result svcGetThreadPriority(s32 *priority, u32 thread);
void svcSleepThread(s64 nanoseconds);

/* sound */
enum { NDSP_WBUF_FREE, NDSP_WBUF_QUEUED, NDSP_WBUF_PLAYING, NDSP_WBUF_DONE };
enum { NDSP_OUTPUT_STEREO = 1, NDSP_INTERP_LINEAR = 1, NDSP_FORMAT_STEREO_PCM16 = 6 };
typedef struct { const void *data_vaddr; u32 nsamples; volatile u8 status; } ndspWaveBuf;
Result ndspInit(void);
void ndspExit(void);
void ndspSetOutputMode(int mode);
void ndspChnReset(int channel);
void ndspChnSetInterp(int channel, int kind);
void ndspChnSetRate(int channel, float rate);
void ndspChnSetFormat(int channel, u16 format);
void ndspChnSetMix(int channel, float loudness[12]);
void ndspChnWaveBufAdd(int channel, ndspWaveBuf *buffer);
Result DSP_FlushDataCache(const void *address, u32 size);
void *linearAlloc(size_t size);
#endif
