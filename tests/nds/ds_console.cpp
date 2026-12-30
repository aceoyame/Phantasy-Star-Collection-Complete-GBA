// ds_console.cpp - a Nintendo DS for the tests, without a window: the core of melonDS (GPL 3, not part of the collection).
// Used from Python through ctypes, see ds_console.py.
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>
#include <unistd.h>
#include "Args.h"
#include "NDS.h"
#include "NDSCart.h"
#include "Platform.h"
#include "Savestate.h"
using namespace melonDS;

static NDS *console;
static bool has_stopped;
static int log_level = 3;
static u32 pictures[2][256 * 192];

namespace melonDS::Platform
{
struct FileHandle { FILE *file; };
void SignalStop(StopReason reason, void *) { has_stopped = true; fprintf(stderr, "console stopped: %d\n", (int)reason); }
std::string GetLocalFilePath(const std::string &name) { return name; }
FileHandle *OpenFile(const std::string &path, FileMode mode)
{
    bool exists = access(path.c_str(), F_OK) == 0;
    const char *how = !(mode & Write) ? "rb" : (mode & Preserve) && exists ? "rb+" : (mode & Read) ? "wb+" : "wb";
    if ((mode & NoCreate) && !exists) return nullptr;
    FILE *file = fopen(path.c_str(), how);
    return file ? new FileHandle{file} : nullptr;
}
FileHandle *OpenLocalFile(const std::string &path, FileMode mode) { return OpenFile(path, mode); }
bool FileExists(const std::string &name) { return access(name.c_str(), F_OK) == 0; }
bool LocalFileExists(const std::string &name) { return FileExists(name); }
bool CheckFileWritable(const std::string &path) { return access(path.c_str(), W_OK) == 0; }
bool CheckLocalFileWritable(const std::string &path) { return CheckFileWritable(path); }
bool CloseFile(FileHandle *f) { fclose(f->file); delete f; return true; }
bool IsEndOfFile(FileHandle *f) { return feof(f->file); }
bool FileReadLine(char *text, int count, FileHandle *f) { return fgets(text, count, f->file); }
u64 FilePosition(FileHandle *f) { return ftello(f->file); }
bool FileSeek(FileHandle *f, s64 at, FileSeekOrigin from)
{
    return !fseeko(f->file, at, from == FileSeekOrigin::Start ? SEEK_SET : from == FileSeekOrigin::Current ? SEEK_CUR : SEEK_END);
}
void FileRewind(FileHandle *f) { rewind(f->file); }
u64 FileRead(void *data, u64 size, u64 count, FileHandle *f) { return fread(data, size, count, f->file); }
bool FileFlush(FileHandle *f) { return !fflush(f->file); }
u64 FileWrite(const void *data, u64 size, u64 count, FileHandle *f) { return fwrite(data, size, count, f->file); }
u64 FileWriteFormatted(FileHandle *f, const char *how, ...)
{
    va_list words; va_start(words, how); int n = vfprintf(f->file, how, words); va_end(words); return n;
}
u64 FileLength(FileHandle *f)
{
    off_t at = ftello(f->file); fseeko(f->file, 0, SEEK_END); off_t size = ftello(f->file); fseeko(f->file, at, SEEK_SET); return size;
}
void Log(LogLevel level, const char *how, ...)
{
    if ((int)level < log_level) return;
    va_list words; va_start(words, how); vfprintf(stderr, how, words); va_end(words);
}
struct Thread { std::thread thread; };
Thread *Thread_Create(std::function<void()> work) { return new Thread{std::thread(work)}; }
void Thread_Free(Thread *t) { if (t->thread.joinable()) t->thread.detach(); delete t; }
void Thread_Wait(Thread *t) { t->thread.join(); }
struct Semaphore { std::mutex lock; std::condition_variable changed; int count = 0; };
Semaphore *Semaphore_Create() { return new Semaphore; }
void Semaphore_Free(Semaphore *s) { delete s; }
void Semaphore_Reset(Semaphore *s) { std::lock_guard<std::mutex> l(s->lock); s->count = 0; }
void Semaphore_Wait(Semaphore *s) { std::unique_lock<std::mutex> l(s->lock); s->changed.wait(l, [s] { return s->count > 0; }); s->count--; }
bool Semaphore_TryWait(Semaphore *s, int ms)
{
    std::unique_lock<std::mutex> l(s->lock);
    if (!s->changed.wait_for(l, std::chrono::milliseconds(ms), [s] { return s->count > 0; })) return false;
    s->count--; return true;
}
void Semaphore_Post(Semaphore *s, int count) { { std::lock_guard<std::mutex> l(s->lock); s->count += count; } s->changed.notify_all(); }
struct Mutex { std::mutex lock; };
Mutex *Mutex_Create() { return new Mutex; }
void Mutex_Free(Mutex *m) { delete m; }
void Mutex_Lock(Mutex *m) { m->lock.lock(); }
void Mutex_Unlock(Mutex *m) { m->lock.unlock(); }
bool Mutex_TryLock(Mutex *m) { return m->lock.try_lock(); }
void Sleep(u64 us) { usleep(us); }
u64 GetMSCount() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
u64 GetUSCount() { return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
void WriteNDSSave(const u8 *, u32, u32, u32, void *) {}
void WriteGBASave(const u8 *, u32, u32, u32, void *) {}
void WriteFirmware(const Firmware &, u32, u32, void *) {}
void WriteDateTime(int, int, int, int, int, int, void *) {}
void MP_Begin(void *) {} void MP_End(void *) {}
int MP_SendPacket(u8 *, int, u64, void *) { return 0; } int MP_RecvPacket(u8 *, u64 *, void *) { return 0; }
int MP_SendCmd(u8 *, int, u64, void *) { return 0; } int MP_SendReply(u8 *, int, u64, u16, void *) { return 0; }
int MP_SendAck(u8 *, int, u64, void *) { return 0; } int MP_RecvHostPacket(u8 *, u64 *, void *) { return 0; }
u16 MP_RecvReplies(u8 *, u64, u16, void *) { return 0; }
int Net_SendPacket(u8 *, int, void *) { return 0; } int Net_RecvPacket(u8 *, void *) { return 0; }
void Camera_Start(int, void *) {} void Camera_Stop(int, void *) {} void Camera_CaptureFrame(int, u32 *, int, int, bool, void *) {}
void Mic_Start(void *) {} void Mic_Stop(void *) {} int Mic_ReadInput(s16 *, int, void *) { return 0; }
AACDecoder *AAC_Init() { return nullptr; } void AAC_DeInit(AACDecoder *) {} bool AAC_Configure(AACDecoder *, int, int) { return false; }
bool AAC_DecodeFrame(AACDecoder *, const void *, int, void *, int) { return false; }
bool Addon_KeyDown(KeyType, void *) { return false; } void Addon_RumbleStart(u32, void *) {} void Addon_RumbleStop(void *) {}
float Addon_MotionQuery(MotionQueryType, void *) { return 0; }
DynamicLibrary *DynamicLibrary_Load(const char *) { return nullptr; } void DynamicLibrary_Unload(DynamicLibrary *) {}
void *DynamicLibrary_LoadFunction(DynamicLibrary *, const char *) { return nullptr; }
}

namespace melonDS { extern u32 ds_ring[65536][4]; extern u32 ds_ring_at; extern bool ds_ring_on; extern unsigned long long ds_waited; extern int ds_cache; extern u32 ds_stale[256][4], ds_stale_count[2], ds_misses[2]; void ds_cache_clear(); }
extern "C" {
void ds_trace(int on) { ds_ring_on = on; }
u32 ds_traced(u32 *to) { memcpy(to, ds_ring, sizeof ds_ring); return ds_ring_at; }
unsigned ds_waited_cycles() { unsigned n = ds_waited; ds_waited = 0; return n; }     // of the first processor since the last call
void ds_flush() { fflush(nullptr); }                      // what was written to the card comes to its file
void ds_caches(int mode) { ds_cache_clear(); ds_cache = mode; }
void ds_cache_report(u32 *to) { memcpy(to, ds_stale_count, 8); memcpy(to + 2, ds_misses, 8); memcpy(to + 4, ds_stale, sizeof ds_stale); memset(ds_misses, 0, 8); }
void ds_log(int level) { log_level = level; }

int ds_open(const u8 *program, u32 size, const char *card)
{
    NDSArgs args;
    args.JIT = std::nullopt;
    console = new NDS(std::move(args), nullptr);
    NDSCart::NDSCartArgs with;
    with.SDCard = FATStorageArgs{card, 0, false, std::nullopt};
    auto cart = NDSCart::ParseROM(program, size, nullptr, std::move(with));
    if (!cart) return 0;
    console->SetNDSCart(std::move(cart));
    console->Reset();
    console->SetupDirectBoot("collection.nds");
    console->Start();
    return 1;
}

// keys: A B SELECT START RIGHT LEFT UP DOWN R L X Y from bit 0, 1 = held; touch: x < 0 = no
int ds_frame(u32 keys, int x, int y)
{
    void *top, *bottom;
    u32 mask = ~keys & 0xFFF;
    console->SetKeyMask((mask & 0x3FF) | (mask & 0xC00) << 6);
    if (x < 0) console->ReleaseScreen(); else console->TouchScreen(x, y);
    console->RunFrame();
    if (console->GPU.GetFramebuffers(&top, &bottom) && top && bottom) {
        memcpy(pictures[0], top, sizeof pictures[0]);
        memcpy(pictures[1], bottom, sizeof pictures[1]);
    }
    return !has_stopped;
}

const u32 *ds_picture(int screen) { return pictures[screen]; }
int ds_sound(s16 *out, int most) { return console->SPU.ReadOutput(out, most); }
/* The fast memory of the first processor (DTCM at FFFFC000, ITCM at 0), registers in whole words, everything else. */
void ds_read(u32 address, u8 *to, u32 size)
{
    if (address >> 24 == 4 && !(address & 3) && !(size & 3)) {
        for (u32 i = 0; i < size; i += 4) { u32 w = console->ARM9Read32(address + i); memcpy(to + i, &w, 4); }
        return;
    }
    for (u32 i = 0; i < size; i++) {
        u32 a = address + i;
        to[i] = a >= 0xFFFFC000 ? console->ARM9.DTCM[a & 0x3FFF] : a < 0x02000000 ? console->ARM9.ITCM[a & 0x7FFF] : console->ARM9Read8(a);
    }
}
void ds_write(u32 address, const u8 *from, u32 size)
{
    for (u32 i = 0; i < size; i++) {
        u32 a = address + i;
        if (a >= 0xFFFFC000) console->ARM9.DTCM[a & 0x3FFF] = from[i];
        else console->ARM9Write8(a, from[i]);
    }
}
u32 ds_register(int processor, int number)
{
    ARM *cpu = processor == 9 ? (ARM *)&console->ARM9 : (ARM *)&console->ARM7;
    return number == 16 ? cpu->CPSR : cpu->R[number];
}
int ds_state(u8 *data, u32 size, int store)
{
    Savestate state(data, size, store);
    if (state.Error) return 0;
    console->DoSavestate(&state);
    if (!store) ds_cache_clear();
    if (store) state.Finish();
    return state.Error ? 0 : (int)state.Length();
}
}
