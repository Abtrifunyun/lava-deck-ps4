import pathlib
import re
import subprocess
import tempfile

here = pathlib.Path(__file__).resolve().parent
code = (here.parents[1] / "probe" / "sys.c").read_text(encoding="utf-8")
part = re.search(r"static struct \{ void\* \(\*fn\).*?\n}\n\nint threadStart.*?\n}\n", code, re.S)[0]
main = r"""
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
static int fail;
static int scePthreadCreate(void* t, const void* a, void* (*fn)(void*), void* arg, const char* n) {
    (void)a; (void)n;
    return fail ? -5 : pthread_create((pthread_t*)t, NULL, fn, arg);
}
#define SC_PRX
""" + part + r"""
static volatile int go; static int ran;
static void* work(void* a) { while (!go) usleep(500); __atomic_add_fetch(&ran, (int)(long)a, __ATOMIC_RELAXED); return NULL; }
int main(void) {
    int bad = 0;
    for (int i = 0; i < 16; i++) bad += threadStart(work, (void*)1L, "t") < 0;
    bad += threadsLive() != 16;
    bad += threadStart(work, (void*)1L, "one too many") >= 0 || threadsLive() != 16;
    go = 1;
    for (time_t t = time(NULL); threadsLive() && time(NULL) - t < 20;) usleep(1000);
    bad += threadsLive() != 0 || ran != 16;
    fail = 1; bad += threadStart(work, (void*)1L, "refused") >= 0 || threadsLive() != 0; fail = 0;
    for (int r = 0; r < 300; r++) { while (threadStart(work, (void*)1L, "again") < 0) usleep(100); }
    for (time_t t = time(NULL); threadsLive() && time(NULL) - t < 20;) usleep(1000);
    bad += threadsLive() != 0 || ran != 316;
    printf("ran %d, left %d: %s\n", ran, threadsLive(), bad ? "FAILED" : "ok");
    return bad;
}
"""
with tempfile.TemporaryDirectory() as d:
    c, exe = pathlib.Path(d, "t.c"), pathlib.Path(d, "t.exe")
    c.write_text(main)
    subprocess.run(["gcc", "-std=gnu11", "-O2", "-o", exe, c, "-lpthread"], check=True)
    raise SystemExit(subprocess.run([exe]).returncode)
