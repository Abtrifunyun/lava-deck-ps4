#define _CRT_SECURE_NO_WARNINGS
#include <dirent.h>
#include <fcntl.h>
#include <io.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

void bgmStart(void);

static char g_root[400];
static uint64_t g_clockUs = 1000000;
static FILE* g_sound;
static uint64_t g_written;
static struct {
    uint32_t ms;
    char text[400];
} g_script[64];
static int g_steps, g_step;
static double g_sentAt;
static int g_waiting;
static int g_failPort;

static double realMs(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000.0 + t.tv_nsec / 1e6;
}

static const char* real(const char* path) {
    static char ring[4][800];
    static int at;
    at = (at + 1) % 4;
    snprintf(ring[at], sizeof(ring[at]), "%s%s", g_root, path);
    return ring[at];
}

static void tick(void) {
    while (g_step < g_steps && g_clockUs >= g_script[g_step].ms * 1000ull) {
        FILE* f = fopen(real("/user/data/ShellCompanion/ps4/cmd"), "wb");
        for (char* p = g_script[g_step].text; f && *p; p++) fputc(*p == ';' ? '\n' : *p, f);
        if (f) fclose(f);
        printf("[%8.3f] sent: %s\n", g_clockUs / 1e6, g_script[g_step].text);
        g_sentAt = realMs();
        g_waiting = 1;
        g_step++;
    }
}

int sysOpen(const char* path, int flags, int mode) {
    (void)mode;
    if (flags & 0x20000) {
        struct stat s;
        return stat(real(path), &s) == 0 ? 5000 : -2;
    }
    int f = _O_BINARY;
    f |= (flags & 1) ? _O_WRONLY : _O_RDONLY;
    if (flags & 0x0200) f |= _O_CREAT;
    if (flags & 0x0400) f |= _O_TRUNC;
    return _open(real(path), f, 0666);
}
int sysWrite(int fd, const void* b, size_t n) { return _write(fd, b, (unsigned)n); }
int sysRead(int fd, void* b, size_t n) { return _read(fd, b, (unsigned)n); }
static int g_listed;
int sysClose(int fd) {
    if (fd == 5000) return g_listed = 0;
    return _close(fd);
}
int sysMkdir(const char* p, int m) { (void)m; return mkdir(real(p)); }
int sysFsync(int fd) { (void)fd; return 0; }
int sysExists(const char* p) { struct stat s; return stat(real(p), &s) == 0; }
void sysSleepMs(uint32_t ms) { g_clockUs += ms * 1000ull; tick(); }
uint64_t sysNowUs(void) { return g_clockUs; }
void* sysMap(size_t n) { return calloc(1, n); }
void sysUnmap(void* p, size_t n) { (void)n; free(p); }
int sysUnlink(const char* p) { return _unlink(real(p)); }
int sysRename(const char* a, const char* b) { _unlink(real(b)); return rename(real(a), real(b)) ? -1 : 0; }
int64_t sysSeek(int fd, int64_t off, int whence) { return _lseeki64(fd, off, whence == 2 ? SEEK_END : SEEK_SET); }
int sysGetdents(int fd, void* buf, size_t n) {
    (void)fd;
    if (g_listed) return 0;
    g_listed = 1;
    DIR* d = opendir(real("/user/data/ShellCompanion/ps4"));
    size_t at = 0;
    for (struct dirent* e; d && (e = readdir(d));) {
        const size_t len = strlen(e->d_name), rec = (8 + len + 1 + 3) & ~(size_t)3;
        if (at + rec > n) break;
        uint8_t* p = (uint8_t*)buf + at;
        memset(p, 0, rec);
        p[4] = (uint8_t)rec;
        p[5] = (uint8_t)(rec >> 8);
        p[7] = (uint8_t)len;
        memcpy(p + 8, e->d_name, len);
        at += rec;
    }
    if (d) closedir(d);
    return (int)at;
}
void sysExit(int c) { exit(c); }
long sysCall(long a, long b, long c, long d, long e, long f, long g) { (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; return -1; }
int libLoad(const char* n) { (void)n; return 0; }
void* libSym(int h, const char* s) { (void)h; (void)s; return NULL; }
int fmtv(char* o, size_t c, const char* f, va_list ap) { return vsnprintf(o, c, f, ap); }
int fmt(char* o, size_t c, const char* f, ...) {
    va_list ap;
    va_start(ap, f);
    const int n = vsnprintf(o, c, f, ap);
    va_end(ap);
    return n < (int)c ? n : (int)c - 1;
}
void logOpen(const char* n) { (void)n; }
void logLine(const char* f, ...) {
    va_list ap;
    va_start(ap, f);
    printf("[%8.3f] log: ", g_clockUs / 1e6);
    vprintf(f, ap);
    printf("\n");
    va_end(ap);
}
void notify(const char* f, ...) {
    va_list ap;
    va_start(ap, f);
    printf("[%8.3f] TOAST: ", g_clockUs / 1e6);
    vprintf(f, ap);
    printf("\n");
    va_end(ap);
}
int companionMayStart(const char* beat) { (void)beat; return 1; }
int companionSwapped(void) { return 0; }
int threadStart(void* (*fn)(void*), void* a, const char* n) { (void)n; fn(a); return 0; }
void firmware(char* o, size_t c) { snprintf(o, c, "13.52"); }

int sceKernelUsleep(unsigned us) { g_clockUs += us; return 0; }
int32_t sceAudioOutInit(void) { return 0; }
int32_t sceAudioOutOpen(int32_t u, int32_t t, int32_t i, uint32_t l, uint32_t f, uint32_t p) {
    (void)u; (void)t; (void)i; (void)l; (void)f; (void)p;
    return g_failPort ? (int32_t)0x80260005 : 7;
}
int32_t sceAudioOutOutput(int32_t h, const void* p) {
    (void)h;
    if (!p) return 0;  // waits for the last grain's end
    if (g_waiting) {
        printf("[%8.3f] FIRST SOUND %.1f ms of work after the command\n", g_clockUs / 1e6, realMs() - g_sentAt);
        g_waiting = 0;
    }
    const uint64_t due = g_clockUs * 48 / 1000;
    static const int16_t quiet[2] = {0, 0};
    while (g_written < due) {
        fwrite(quiet, 4, 1, g_sound);
        g_written++;
    }
    fwrite(p, 4, 1024, g_sound);
    g_written += 1024;
    g_clockUs += 1024ull * 1000000 / 48000;
    tick();
    return 0;
}
int32_t sceAudioOutClose(int32_t h) { (void)h; return 0; }
int32_t sceAudioOutSetVolume(int32_t h, int32_t f, int32_t* v) {
    (void)h; (void)f;
    printf("[%8.3f] volume %d\n", g_clockUs / 1e6, (int)v[0]);
    return 0;
}

int main(int argc, char** argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc < 4) return 2;
    snprintf(g_root, sizeof(g_root), "%s", argv[1]);
    g_sound = fopen(argv[2], "wb");
    for (int i = 3; i + 1 < argc && g_steps < 64; i += 2) {
        g_script[g_steps].ms = (uint32_t)atoi(argv[i]);
        snprintf(g_script[g_steps++].text, sizeof(g_script[0].text), "%s", argv[i + 1]);
    }
    bgmStart();
    fclose(g_sound);
    printf("END\n");
    return 0;
}
