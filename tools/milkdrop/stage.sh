P="$(cd "$(dirname "$0")/../.." && pwd -W)"; MD=C:/PS4Dev/milkdrop; M=$MD/src/mesa-26.0.8; B=$MD/build/mesa-pc; LAB=$MD/build/lab; O=$MD/lab/stage; T=$P/tools/preset-lab
PAC=C:/PS4Dev/pacbrew-ps4/opt/pacbrew/ps4/openorbis/usr/include; FT="${FREETYPE_DLL:-/c/Program Files/Eclipse Adoptium/jdk-17.0.20.101-hotspot/bin/freetype.dll}"
mkdir -p $O/obj $O/disk/data/spin; cp -u "$FT" $O/freetype.dll
C2D=$P/libcross2d; CI="$C2D/include"
DEF="-D__PS4__ -DPS4_MESA -D__SDL2__ -D__GL2__ -D__GLES2__ -D__CROSS2D__ -DLIBCONFIG_STATIC -DNO_KEYBOARD -DC2D_SCREEN_WIDTH=1920 -DC2D_SCREEN_HEIGHT=1080 -D__VERSION_MAJOR__=1 -D__VERSION_MINOR__=29 -DKHRONOS_STATIC -DGL_GLES_PROTOTYPES=1 -DPROJECTM_STATIC_DEFINE -DSDL_MAIN_HANDLED -DNDEBUG"
INC="-include $T/stage/windows_names.h -I$T/stage -I$T/rehearsal -I$M/include -I$M/src/gallium/frontends/ps4 -I$P/third_party/ps4-kit/gpu -I$P/third_party/projectm/src/api/include -I$LAB/projectm/src/api/include -I$CI -I$CI/cross2d/platforms/ps4 -I$CI/cross2d/platforms/posix -I$PAC -I$PAC/freetype2 -I$P/src -I$P/third_party/shell-companion/ps4/client"
src="$T/stage/stage.cpp $T/stage/fake_sdl.cpp $T/stage/fake_mpv.cpp $T/stage/fake_http.cpp $T/stage/fake_companion.cpp $T/rehearsal/fake_console.cpp $P/third_party/ps4-kit/gpu/ps4_vk_wsi.cpp"
for f in $P/src/*.cpp; do case $f in */main.cpp|*/mpv_audio.cpp|*/sound_out.cpp) ;; *) src="$src $f";; esac; done
for f in $C2D/source/skeleton/*.cpp $C2D/source/skeleton/sfml/*.cpp $C2D/source/widgets/*.cpp $C2D/source/platforms/gl2/*.cpp $C2D/source/platforms/gl2/shaders/c2d-color.cpp $C2D/source/platforms/gl2/shaders/c2d_texture.cpp $C2D/source/platforms/ps4/ps4_clock.cpp $C2D/source/platforms/posix/*.cpp $C2D/source/platforms/sdl2/sdl2_input.cpp $C2D/source/platforms/sdl2/sdl2_mutex.cpp $C2D/source/platforms/sdl2/sdl2_renderer.cpp; do
  case $f in */config.cpp|*/config_group.cpp|*/config_option.cpp|*/configbox.cpp|*/physicsworld.cpp) ;; *) src="$src $f";; esac; done
jobs=0; : > $O/errors.txt
for f in $src; do o=$O/obj/$(basename $(dirname $f))_$(basename $f).o
  if [ ! -s $o ] || [ -n "$(find $f $P/src $T/stage $T/rehearsal $CI -newer $o -name '*.[ch]*' 2>/dev/null | head -1)" ]; then
    ( g++ -std=c++20 -O1 -g -w $DEF $INC -c $f -o $o 2>> $O/errors.txt || rm -f $o ) & jobs=$((jobs+1)); [ $((jobs % 10)) = 0 ] && wait
  fi; done; wait
grep -E "error" $O/errors.txt | sort | uniq -c | sort -rn | head -${1:-25} | cut -c1-230; grep -q error $O/errors.txt && exit 1
PM=$(find $LAB/projectm -name "libprojectM-4.a"); libs=""; for l in src/gallium/frontends/ps4/libps4gl.a src/gallium/drivers/zink/libzink.a src/gallium/auxiliary/libgallium.a src/mesa/libmesa.a src/mesa/libmesa_sse41.a src/mesa/glapi/glapi/libglapi_bridge.a src/mesa/glapi/shared-glapi/libglapi.a src/compiler/glsl/libglsl.a src/compiler/glsl/glcpp/libglcpp.a src/vulkan/util/libvulkan_util.a src/vulkan/runtime/libvulkan_lite_runtime.a src/compiler/spirv/libvtn.a src/compiler/nir/libnir.a src/compiler/libcompiler.a src/util/libmesa_util.a src/util/libmesa_util_simd.a src/util/libmesa_util_clflush.a src/util/libmesa_util_clflushopt.a src/util/libparson.a src/util/libxmlconfig.a src/util/blake3/libblake3.a src/c11/impl/libmesa_util_c11.a; do [ -s $B/$l ] && libs="$libs $B/$l"; done
g++ -static -g $O/obj/*.o -Wl,--wrap=ps4gl_swap_buffers -Wl,--wrap=_Z7timeNowv -Wl,--wrap=_Z17makeScreenProgramPKcS0_ -Wl,--start-group $PM $libs -Wl,--end-group -L$MD/lab/ff/lib $MD/lab/zl/libz.a -Wl,-Bdynamic -lavformat -lavcodec -lavutil -lswresample $O/freetype.dll -Wl,-Bstatic -lpsapi -lgdi32 -lversion -lws2_32 -lsynchronization -lole32 -luuid -o $O/stage.exe > $O/link.txt 2>&1; grep -E "undefined|error|multiple" $O/link.txt | sed 's/.*undefined/undefined/' | sort | uniq -c | sort -rn | head -${1:-25} | cut -c1-200
ls -la $O/stage.exe
