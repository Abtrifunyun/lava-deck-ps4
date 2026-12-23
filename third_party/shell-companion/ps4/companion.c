/**
 * Shell Companion's PS4 module, sc_companion.prx: the player (ps4/bgm) and
 * the music watch (ps4/mcw), one module loaded into SceShellUI once a boot.
 * module_start only starts their threads, so the shell, which waits for it,
 * is never kept waiting.
 */

#include <stddef.h>

#include "bgm/bgm.h"
#include "companion.h"
#include "probe/sys.h"

void bgmStart(void);
void mcwStart(void);

#ifdef SC_LIVE_UPDATE  // test builds only: a published plugin changes with a restart of the PS4
int sceKernelLoadStartModule(const char* path, size_t args, const void* argp, uint32_t flags, void* opt, int* res);

#define SWAP_MAGIC 0x50415753u
struct Swap {
    uint32_t magic;
    volatile int* gone;  // in the copy before: set once it has let go
};
static volatile int g_gone;
static volatile int* g_before;
#endif

static void note(const char* file, const char* line, int n) {
    const int fd = sysOpen(file, SC_O_WRONLY | SC_O_CREAT | SC_O_TRUNC, 0666);
    if (fd < 0) return;
    sysWrite(fd, line, (size_t)n);
    sysClose(fd);
}

// BEGIN otherCopy
// The beat_ms in a file, 0 if there is none.
static uint64_t beatIn(const char* file) {
    char text[2048];
    const int fd = sysOpen(file, SC_O_RDONLY, 0);
    if (fd < 0) return 0;
    const int n = (int)sysRead(fd, text, sizeof(text) - 1);
    sysClose(fd);
    text[n > 0 ? n : 0] = 0;
    for (const char* p = text; *p; p++) {
        if (memcmp(p, "beat_ms=", 8) != 0) continue;
        uint64_t v = 0;
        for (p += 8; *p >= '0' && *p <= '9'; p++) v = v * 10 + (uint64_t)(*p - '0');
        return v;
    }
    return 0;
}

// Whether another copy writes that file: a beat that looks recent must also
// move, as one left from before a restart of the PS4 can look recent too.
static int otherCopy(const char* file) {
    uint64_t was = beatIn(file);
    if (!was) {
        sysSleepMs(300);  // the test app deletes the files, a live copy puts them back
        was = beatIn(file);
    }
    const uint64_t now = sysNowUs() / 1000u;
    if (!was || was > now || now - was > 4000u) return 0;
    for (int w = 0; w < 25; w++) {
        sysSleepMs(100);
        const uint64_t v = beatIn(file);
        if (v && v != was) return 1;
    }
    return 0;
}
// END otherCopy

#ifdef SC_LIVE_UPDATE
int companionSwapped(void) { return g_before != NULL; }

int companionMayStart(const char* beat) {
    if (!g_before) return !otherCopy(beat);
    for (int w = 0; w < 6000 && !*g_before; w++) sysSleepMs(10);
    return 1;
}

int companionSwap(void) {
    static struct Swap swap;
    char path[200], line[320];
    const int fd = sysOpen(SC_BGM_DIR "/swap-now", SC_O_RDONLY, 0);
    if (fd < 0) return 0;
    int n = (int)sysRead(fd, path, sizeof(path) - 1);
    sysClose(fd);
    sysUnlink(SC_BGM_DIR "/swap-now");
    while (n > 0 && (path[n - 1] == '\n' || path[n - 1] == '\r')) n--;
    if (n <= 0) return 0;
    path[n] = 0;
    swap.magic = SWAP_MAGIC;
    swap.gone = &g_gone;
    int res = 0;
    const int h = sceKernelLoadStartModule(path, sizeof(swap), &swap, 0, NULL, &res);
    if (h < 0) {
        note(SC_BGM_DIR "/swap.log", line, fmt(line, sizeof(line), "swap: refused 0x%08X, %s: this copy goes on\n", (unsigned)h, path));
        return 0;
    }
    const uint64_t t0 = sysNowUs();
    const int held = mcwRelease(1);
    bgmStop();
    for (int w = 0; w < 2000 && threadsLive() > 1; w++) sysSleepMs(10);
    note(SC_BGM_DIR "/swap.log", line,
         fmt(line, sizeof(line), "swap: loaded 0x%08X, let go in %u ms, held %d, threads left %d\n", (unsigned)h,
             (unsigned)((sysNowUs() - t0) / 1000u), held, threadsLive() - 1));
    g_gone = 1;
    return 1;
}
#else
int companionSwapped(void) { return 0; }
int companionMayStart(const char* beat) { return !otherCopy(beat); }
#endif

__attribute__((visibility("default"))) int module_start(size_t args, const void* argp) {
#ifdef SC_LIVE_UPDATE
    const struct Swap* swap = (const struct Swap*)argp;
    if (args == sizeof(*swap) && swap && swap->magic == SWAP_MAGIC) g_before = swap->gone;
#else
    (void)args;
    (void)argp;
#endif
    bgmStart();
    mcwStart();
    return 0;
}

// Called when GoldHEN unloads the module (PROCESS_PRX_UNLOAD) so a new build
// can be loaded without rebooting: end the watch thread and un-hook the shell,
// then end the player and close audio, before the module's code is freed.
__attribute__((visibility("default"))) int module_stop(size_t args, const void* argp) {
    (void)args;
    (void)argp;
    const uint64_t t0 = sysNowUs();
    const int held = mcwRelease(0);
    bgmStop();
    for (int w = 0; w < 2000 && threadsLive() > 0; w++) sysSleepMs(10);
    const int threads = threadsLive();
    sysSleepMs(300);  // the last few instructions of a thread or a call
    char line[96];
    note(SC_BGM_DIR "/stop.txt", line, fmt(line, sizeof(line), "stop: hooks and calls held %d, threads left %d, %u ms\n", held, threads,
                      (unsigned)((sysNowUs() - t0) / 1000u)));
    return held || threads ? 1 : 0;  // 1: not safe to unload
}
