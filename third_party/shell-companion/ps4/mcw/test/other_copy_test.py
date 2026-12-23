import pathlib
import re
import subprocess
import tempfile

code = (pathlib.Path(__file__).resolve().parents[2] / "companion.c").read_text(encoding="utf-8")
part = re.search(r"// BEGIN otherCopy\n(.*?)// END otherCopy", code, re.S)[1]
main = r"""
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static uint64_t clockMs = 5000000, beatAt, gapMs, backAt, last;  // ms
static int live;
static void step(unsigned ms) {
    for (unsigned i = 0; i < ms; i += 10) {
        clockMs += 10;
        if (live && clockMs >= backAt && clockMs - last >= gapMs) last = beatAt = clockMs;
    }
}
#define SC_O_RDONLY 0
#define sysSleepMs(ms) step(ms)
#define sysNowUs() (clockMs * 1000u)
#define sysClose(fd) (void)(fd)
static int sysOpen(const char* p, int a, int b) { (void)p; (void)a; (void)b; return beatAt ? 3 : -1; }
static long sysRead(int fd, char* t, size_t n) {
    (void)fd;
    return snprintf(t, n, "protocol=1\nstate=playing\nfile=/a/beat_ms song.mp3\nbeat_ms=%llu\ntitle=x\n", (unsigned long long)beatAt);
}
""" + part + r"""
static int run(const char* what, int want, uint64_t beat, int alive, uint64_t back) {
    beatAt = last = beat; live = alive; gapMs = 1000; backAt = clockMs + back;
    const uint64_t t = clockMs; const int got = otherCopy("f");
    printf("%-52s %s  (%llu ms)\n", what, got == want ? "ok" : "FAILED", (unsigned long long)(clockMs - t));
    return got != want;
}
int main(void) {
    int bad = 0;
    bad += run("no file at all, first start", 0, 0, 0, 0);
    bad += run("old file from an hour ago", 0, clockMs - 3600000, 0, 0);
    bad += run("file from before a restart, clock now lower", 0, clockMs + 900000, 0, 0);
    bad += run("file from before a restart that looks recent", 0, clockMs - 500, 0, 0);
    bad += run("another copy running", 1, clockMs - 400, 1, 0);
    bad += run("another copy, its file deleted 200 ms ago", 1, 0, 1, 60);
    return bad;
}
"""
with tempfile.TemporaryDirectory() as d:
    c, exe = pathlib.Path(d, "t.c"), pathlib.Path(d, "t.exe")
    c.write_text(main)
    subprocess.run(["gcc", "-std=gnu11", "-O1", "-Wall", "-o", exe, c], check=True)
    raise SystemExit(subprocess.run([exe]).returncode)
