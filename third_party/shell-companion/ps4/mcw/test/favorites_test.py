import pathlib
import subprocess
import tempfile

HERE = pathlib.Path(__file__).resolve().parents[2]
main = r"""
#include "favorites.h"
#include <stdio.h>
#include <string.h>
static int bad;
static void line(const char* path, const char* want) {
    char b[200];
    const char* got = favoriteLine(path, b, sizeof(b));
    if (strcmp(got, want)) { bad++; printf("FAILED line %s -> %s\n", path, got); }
}
static void path(const char* l, int slot, const char* want) {
    char b[200] = "";
    const int n = favoritePath(l, strlen(l), slot, b, sizeof(b));
    if (want ? n != (int)strlen(want) || strcmp(b, want) : n) { bad++; printf("FAILED path %s %d -> %d %s\n", l, slot, n, b); }
}
int main(void) {
    line("/user/data/Music/a b.mp3", "/data/Music/a b.mp3");
    line("/mnt/usb0/x/a.flac", "/mnt/usb/x/a.flac");
    line("/mnt/usb7/a.flac", "/mnt/usb/a.flac");
    line("/mnt/usb/a.flac", "/mnt/usb/a.flac");
    line("/user/dat", "/user/dat");
    line("", "");
    line("http://a/b", "http://a/b");
    path("/data/Music/a.mp3", 0, "/user/data/Music/a.mp3");
    path("/data/Music/a.mp3", 1, NULL);
    path("/mnt/usb/x/a.flac", 0, "/mnt/usb0/x/a.flac");
    path("/mnt/usb/x/a.flac", 7, "/mnt/usb7/x/a.flac");
    path("/mnt/usb/x/a.flac", 8, NULL);
    path("/other/a.mp3", 0, "/other/a.mp3");
    path("", 0, "");
    char small[12] = "";
    if (favoritePath("/data/Music/a.mp3", 17, 0, small, sizeof(small))) { bad++; puts("FAILED small"); }
    char cut[6];
    if (strlen(favoriteLine("/mnt/usb0/long name.mp3", cut, sizeof(cut))) != 5) { bad++; puts("FAILED cut"); }
    puts(bad ? "FAILED" : "ok");
    return bad;
}
"""
with tempfile.TemporaryDirectory() as d:
    c, exe = pathlib.Path(d, "t.c"), pathlib.Path(d, "t.exe")
    c.write_text(main)
    subprocess.run(["gcc", "-std=gnu11", "-O1", "-Wall", "-Wextra", "-fsanitize=undefined", "-fsanitize-trap=undefined",
                    "-I", HERE, "-o", exe, c], check=True)
    raise SystemExit(subprocess.run([exe]).returncode)
