import pathlib
import re
import subprocess
import tempfile

code = (pathlib.Path(__file__).resolve().parents[2] / "bgm" / "bgm.c").read_text(encoding="utf-8")
part = re.search(r"// BEGIN port\n(.*?)// END port", code, re.S)[1]
old = part.replace(re.search(r"static void portClose\(void\) \{.*?\n\}\n", part, re.S)[0],
                   "static void portClose(void) { if (g_port >= 0) g_aoClose(g_port); g_port = -1; }\n")
main = r"""
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define GRAIN 1024
#define RATE 48000
#define SC_BGM_PORT "port"
#define logLine(...) (void)0
#define notify(...) (void)0
static int g_port = -1, g_portType, sticky;
static int used[6];
static uint64_t clockUs, until[6];  // the shell leaves the player six, the last grain plays 21 ms
static int64_t readText(const char* p, char* t, size_t n) { (void)p; (void)t; (void)n; return -1; }
static void applyVolume(void) {}
static inline void sysSleepMs(unsigned ms) { clockUs += ms * 1000u; }
static int32_t g_aoOpen(int u, int t, int i, int g, int r, int f) {
    (void)u; (void)t; (void)i; (void)g; (void)r; (void)f;
    for (int k = 5; k >= 0; k--) if (!used[k]) { used[k] = 1; until[k] = 0; return 0x20000000 | k; }
    return (int32_t)0x80260005;
}
static int32_t g_aoOutput(int32_t h, const void* p) {
    const int k = h & 7;
    if (clockUs < until[k]) clockUs = until[k];
    if (p) until[k] = clockUs + 21333;
    return 0;
}
static int32_t g_aoClose(int32_t h) {
    const int k = h & 7;
    if (!used[k]) return (int32_t)0x80260003;
    if (sticky || clockUs < until[k]) return (int32_t)0x80260002;
    used[k] = 0;
    return 0;
}
""" + "@PART@" + r"""
int main(void) {
    static short grain[GRAIN * 2];
    int n = 0, left = 0;
    for (int round = 0; round < 2; round++) {
        sticky = round;  // then one that never closes
        for (int i = 0; i < 200; i++, n++) {
            if (!portOpen()) { printf("no port after %d songs\n", n); return 1; }
            for (int k = 0; k < 5; k++) g_aoOutput(g_port, grain);
            portClose();
            portClose();
        }
    }
    for (int k = 0; k < 6; k++) left += used[k];
    printf("%d songs, %d port in use at the end\n", n, left);
    return left != 1;
}
"""


def run(what):
    with tempfile.TemporaryDirectory() as d:
        c, exe = pathlib.Path(d, "t.c"), pathlib.Path(d, "t.exe")
        c.write_text(main.replace("@PART@", what))
        subprocess.run(["gcc", "-std=gnu11", "-O1", "-Wall", "-o", exe, c], check=True)
        r = subprocess.run([exe], capture_output=True, text=True)
        return r.returncode, r.stdout.strip()


was, now = run(old), run(part)
print("closed at once (as before):", was[1])
print("as it is now:", now[1])
raise SystemExit(0 if was[0] == 1 and now[0] == 0 else 1)
