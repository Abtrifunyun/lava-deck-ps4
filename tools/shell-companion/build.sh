#!/bin/bash
# Two plugins, with one build stamp:
#   build/shell-companion/sc_companion.prx       published: changes only with a restart of the PS4
#   build/shell-companion/test/sc_companion.prx  for the test app: can be updated live (SC_LIVE_UPDATE)
set -eu
P="$(cd "$(dirname "$0")/../.." && pwd -W)"
SRC=$P/third_party/shell-companion/ps4
OO=${OO_PS4_TOOLCHAIN:-C:/PS4Dev/oo-goldhen/OpenOrbis/PS4Toolchain}
L=${LLVM:-C:/PS4Dev/llvm21/bin}
TOP=${OUT:-$P/build/shell-companion}
printf '#ifndef SC_BUILD_H\n#define SC_BUILD_H\n#define SC_BUILD_STAMP "%s"\n#endif\n' "$(date +%Y%m%d%H%M%S)" > "$SRC/client/sc_build.h"
DBG=""
[ "${SC_DEBUG:-0}" = "1" ] && DBG=" -DSC_DEBUG"
make_plugin() {
OUT=$1
mkdir -p "$OUT"
rm -f "$OUT/sc_companion.prx"
CFLAGS="--target=x86_64-pc-freebsd12-elf -fPIC -fvisibility=hidden -ffreestanding -fno-builtin
        -fno-stack-protector -fno-jump-tables -O2 -isystem $OO/include -DSC_PRX -DSC_COMPANION$DBG $2"
WARN="-Wall -Wextra -Werror"
MODFLAGS="-funwind-tables -fasynchronous-unwind-tables"
build() {
    "$L/clang" $CFLAGS $MODFLAGS $1 -c "$2" -o "$OUT/$3"
}
build "$WARN" "$SRC/probe/prx_crt.c" sc_crt.o
build "$WARN" "$SRC/probe/sys.c" sc_sys.o
build "$WARN" "$SRC/companion.c" sc_companion.o
build "$WARN" "$SRC/bgm/bgm.c" bgm.o
build "-w" "$SRC/bgm/mp3.c" bgm_mp3.o
build "$WARN" "$SRC/bgm/dsp.c" bgm_dsp.o
build "$WARN" "$SRC/mcw/mcw.c" mcw.o
build "$WARN" "$SRC/mcw/hook.c" mcw_hook.o
build "-w" "$SRC/mcw/hde64.c" mcw_hde64.o
EXTRA=""
for each in "$SRC"/bgm/flac.c; do
    if [ -f "$each" ]; then
        build "-w" "$each" bgm_flac.o
        EXTRA="$OUT/bgm_flac.o"
    fi
done
PAGES="-z max-page-size=0x4000 -z common-page-size=0x4000"
"$L/ld.lld" -m elf_x86_64 -pie --script "$OO/link.x" --eh-frame-hdr -e _init $PAGES \
    -o "$OUT/sc_companion.elf" "$OUT/sc_crt.o" "$OUT/sc_sys.o" "$OUT/sc_companion.o" "$OUT/bgm.o" \
    "$OUT/bgm_mp3.o" "$OUT/bgm_dsp.o" $EXTRA "$OUT/mcw.o" "$OUT/mcw_hook.o" "$OUT/mcw_hde64.o" -L"$OO/lib" -lkernel -lSceAudioOut
"$OO/bin/windows/create-fself.exe" -in="$OUT/sc_companion.elf" -out="$OUT/sc_companion.oelf" \
    --lib="$OUT/sc_companion.prx" --paid 0x3800000000000011 > "$OUT/create-fself.log" 2>&1
if ! "$L/llvm-objdump" -p "$OUT/sc_companion.elf" | grep -q EH_FRAME; then
    echo "sc_companion.elf has no PT_GNU_EH_FRAME" >&2
    exit 1
fi
if "$L/llvm-objdump" -p "$OUT/sc_companion.elf" | grep LOAD | grep -qv 'align 2\*\*14'; then
    echo "sc_companion.elf has a LOAD segment not aligned to 16 KB" >&2
    exit 1
fi
ls -l "$OUT/sc_companion.prx"
}
make_plugin "$TOP" ""
make_plugin "$TOP/test" "-DSC_LIVE_UPDATE"
if grep -qa "/swap-now" "$TOP/sc_companion.prx" || ! grep -qa "/swap-now" "$TOP/test/sc_companion.prx"; then
    rm -f "$TOP/sc_companion.prx" "$TOP/test/sc_companion.prx"
    echo "live updating is in the wrong plugin" >&2
    exit 1
fi
