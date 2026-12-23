import pathlib
import re
import subprocess
import tempfile

here = pathlib.Path(__file__).resolve().parent
code = (here.parent / "mcw.c").read_text(encoding="utf-8")
part = re.search(r"// BEGIN brandIconUri\n(.*?)// END brandIconUri", code, re.S)[1]
main = r"""
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define fmt snprintf
static int eq(const char* a, const char* b) { return !strcmp(a, b); }
static int contains(const char* a, const char* b) { return !!strstr(a, b); }
%s
int main(void) {
    const char* spot = "exfile:unique?id=08DF5A636510ED10&path=/system_ex/app/CUSA01780/sce_sys/icon0.png";
    char a[256] = "", b[256] = "", tiny[16];
    int bad = 0;
    bad += brandIconUri(spot, "LAVA09998", a, sizeof(a)) != 1;
    bad += !strstr(a, "path=/user/appmeta/LAVA09998/icon0.png") || strstr(a, "08DF5A636510ED10") != NULL;
    bad += strlen(strstr(a, "id=")) - strlen(strstr(a, "&path")) != 3 + 16;
    bad += brandIconUri(spot, "LAVA01963", b, sizeof(b)) != 1 || !strcmp(a, b);
    bad += brandIconUri(spot, "", b, sizeof(b)) || brandIconUri(spot, "CUSA01780", b, sizeof(b));
    bad += brandIconUri("cxml://QuickMenuPlugin/tex_icon_top_power", "LAVA09998", b, sizeof(b));
    bad += brandIconUri("exfile:unique?id=1&path=/user/appmeta/CUSA00001/icon0.png", "LAVA09998", b, sizeof(b));
    brandIconUri(spot, "LAVA09998", tiny, sizeof(tiny));
    bad += strlen(tiny) >= sizeof(tiny);
    printf("%%s\\n%%s\\n", a, bad ? "FAILED" : "ok");
    return bad;
}
""" % part
with tempfile.TemporaryDirectory() as d:
    c, exe = pathlib.Path(d, "t.c"), pathlib.Path(d, "t.exe")
    c.write_text(main.replace("\\\\n", "\\n"))
    subprocess.run(["gcc", "-std=c11", "-Wall", "-o", exe, c], check=True)
    raise SystemExit(subprocess.run([exe]).returncode)
