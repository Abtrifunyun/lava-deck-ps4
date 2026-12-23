#!/usr/bin/env bash
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd -W 2>/dev/null || pwd)"
export MD=C:/PS4Dev/milkdrop
export OPENORBIS=C:/PS4Dev/pacbrew-ps4/opt/pacbrew/ps4/openorbis
export PS4_SYSROOT=$MD/sysroot PSB=$MD/kit TMPDIR=$MD/tmp
KIT=C:/PS4Dev/src/ps4-kit
KIT_COMMIT=9c4db0d987978a6f8220df19c1b2b7f4ca25ffb1
DL=C:/PS4Dev/dl/milkdrop
L=C:/PS4Dev/llvm21/bin
MESA=$MD/src/mesa-26.0.8
DRM=$MD/src/libdrm-2.4.125
GIT="git -c core.autocrlf=false -c core.longpaths=true -c user.name=Claude -c user.email=noreply@anthropic.com"
mkdir -p $MD/{src,build,logs,tmp,pkgconfig,tools/glslang,tools/winflexbison,tools/shims} $DL C:/PS4Dev/llvm21 C:/PS4Dev/src
export PATH="/c/PS4Dev/milkdrop/tools/shims:/c/PS4Dev/milkdrop/venv/Scripts:/c/PS4Dev/milkdrop/tools/glslang/bin:/c/PS4Dev/milkdrop/tools/winflexbison:$PATH"

get() {
    [ -f "$DL/$2" ] || { curl.exe -sL --fail --retry 3 -o "$DL/$2.part" "$1"; mv "$DL/$2.part" "$DL/$2"; }
    echo "$3 *$DL/$2" | sha256sum -c - > /dev/null || { echo "bad checksum: $2"; exit 1; }
}

step_download() {
    get https://github.com/llvm/llvm-project/releases/download/llvmorg-21.1.6/clang+llvm-21.1.6-x86_64-pc-windows-msvc.tar.xz llvm-win.tar.xz 6fd57e4461f4f30913c6a345dd093d71df963aaf94f1ec80bb5cfb24ebb047a1
    get https://github.com/llvm/llvm-project/releases/download/llvmorg-21.1.6/llvm-project-21.1.6.src.tar.xz llvm-src.tar.xz ae67086eb04bed7ca11ab880349b5f1ab6f50e1b88cda376eaf8a845b935762b
    get https://archive.mesa3d.org/mesa-26.0.8.tar.xz mesa-26.0.8.tar.xz caf1c0061a68e88dfa74967a7e780c0e85d65b6c4e334cd69095a5dc54ad78bc
    get https://dri.freedesktop.org/libdrm/libdrm-2.4.125.tar.xz libdrm-2.4.125.tar.xz d4bae92797a50f81a93524762e0410a49cd84cfa0f997795bc0172ac8fb1d96a
    get https://github.com/KhronosGroup/glslang/releases/download/16.7.0/glslang-16.7.0-windows-x86_64-release.zip glslang.zip 33ac52645145fe2f31f4d7bd451d9b5b8843a38d43efb8945aab49cc9fe28ae1
    get https://github.com/lexxmark/winflexbison/releases/download/v2.5.26/win_flex_bison-2.5.26.zip winflexbison.zip d6b348e63ef2a1101298ace92f70db4ce917af9ac85afd4e822bea9aa7f9e18a
    [ -d $KIT ] || git clone -q -c core.autocrlf=false https://github.com/iHaiDeeZ/ps4-kit.git $KIT
    git -C $KIT checkout -q $KIT_COMMIT
}

step_unpack() {
    python -I $HERE/unpack.py $DL/mesa-26.0.8.tar.xz $MD/src 0
    python -I $HERE/unpack.py $DL/libdrm-2.4.125.tar.xz $MD/src 0
    python -I $HERE/unpack.py $DL/llvm-src.tar.xz $MD/src/llvm21 1 runtimes libcxx libcxxabi libunwind libc cmake llvm/cmake llvm/utils/llvm-lit llvm/utils/lit
    python -I $HERE/unpack.py $DL/llvm-win.tar.xz C:/PS4Dev/llvm21 1 bin lib/clang
    unzip -qo $DL/glslang.zip -d $MD/tools/glslang
    unzip -qo $DL/winflexbison.zip -d $MD/tools/winflexbison
    cp -n $MD/tools/glslang/bin/glslang.exe $MD/tools/glslang/bin/glslangValidator.exe || true
    python -m venv $MD/venv
    $MD/venv/Scripts/python.exe -m pip install -q meson==1.9.1 mako pyyaml packaging
    cp -n $MD/venv/Scripts/python.exe $MD/venv/Scripts/python3.exe || true
    for t in clang clang++ ld.lld llvm-ar llvm-ranlib llvm-readelf llvm-strip; do
        printf '#!/usr/bin/env bash\nexec /c/PS4Dev/llvm21/bin/%s.exe "$@"\n' $t > $MD/tools/shims/$t-21
        chmod +x $MD/tools/shims/$t-21
    done
}

step_patch() {
    cd $MESA
    git init -q -b ps4 .
    git config core.autocrlf false
    git config core.longpaths true
    git config core.safecrlf false
    $GIT add -A -f .
    $GIT commit -q -m "Mesa 26.0.8 release tarball"
    git tag base
    $GIT am -q --whitespace=nowarn $KIT/gpu/mesa-patches/*.patch
    git tag kit
    $GIT am -q --whitespace=nowarn $HERE/mesa-patches/*.patch
}

step_libcxx() {
    bash $KIT/toolchain/prepare-sysroot.sh > $MD/logs/sysroot.log
    local S=$MD/src/llvm21 B=$MD/build/libcxx
    grep -rl '__FreeBSD__' $S/libcxx/include $S/libcxx/src | xargs sed -i -E \
        -e 's/defined\(__FreeBSD__\)/(defined(__FreeBSD__) \&\& !defined(__PS4__))/g' \
        -e 's/^(#[ ]*)ifdef __FreeBSD__/\1if defined(__FreeBSD__) \&\& !defined(__PS4__)/'
    sed -i -E 's/^#elif defined\(SYS_gettid\) && _LIBCPP_HAS_THREAD_API_PTHREAD$/#elif defined(SYS_gettid) \&\& _LIBCPP_HAS_THREAD_API_PTHREAD \&\& !defined(__PS4__)/' $S/libcxxabi/src/cxa_guard_impl.h
    sed -i -E 's/^#if __has_include\(<sys\/sendfile.h>\)$/#if __has_include(<sys\/sendfile.h>) \&\& !defined(__PS4__)/' $S/libcxx/src/filesystem/operations.cpp
    sed -i -E 's/^#  elif defined\(__linux__\)$/#  elif defined(__linux__) || defined(__PS4__)/' $S/libcxx/include/__locale_dir/locale_base_api.h
    sed -i 's/^#  elif defined(__wasi__) || defined(__EMSCRIPTEN__)$/#  elif defined(__wasi__) || defined(__EMSCRIPTEN__) || defined(__PS4__)/' $S/libcxx/include/__config
    sed -i 's/^#  include <sys\/random.h>$/#  include <sys\/random.h>\n#  include <unistd.h>/' $S/libcxx/src/random.cpp
    local F="--target=x86_64-pc-freebsd12-elf -D_GNU_SOURCE -D__PS4__ -D__ORBIS__ -D__OPENORBIS__ -fPIC -funwind-tables -march=btver2 --sysroot=$OPENORBIS -isystem $PS4_SYSROOT/libc-overlay -isystem $OPENORBIS/include"
    cmake --fresh -G Ninja -S $S/runtimes -B $B -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$PS4_SYSROOT \
        -DCMAKE_SYSTEM_NAME=FreeBSD -DCMAKE_C_COMPILER=$L/clang.exe -DCMAKE_CXX_COMPILER=$L/clang++.exe \
        -DCMAKE_AR=$L/llvm-ar.exe -DCMAKE_RANLIB=$L/llvm-ranlib.exe \
        -DCMAKE_C_COMPILER_TARGET=x86_64-pc-freebsd12-elf -DCMAKE_CXX_COMPILER_TARGET=x86_64-pc-freebsd12-elf \
        "-DCMAKE_C_FLAGS=$F" "-DCMAKE_CXX_FLAGS=$F" -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
        "-DLLVM_ENABLE_RUNTIMES=libcxx;libcxxabi" -DLIBCXX_ENABLE_SHARED=OFF -DLIBCXX_ENABLE_STATIC=ON \
        -DLIBCXX_ENABLE_STATIC_ABI_LIBRARY=ON -DLIBCXX_CXX_ABI=libcxxabi -DLIBCXX_HAS_MUSL_LIBC=ON \
        -DLIBCXX_HAS_PTHREAD_API=ON -DLIBCXX_ENABLE_FILESYSTEM=ON -DLIBCXX_ENABLE_TIME_ZONE_DATABASE=OFF \
        -DLIBCXX_USE_COMPILER_RT=OFF -DLIBCXX_INCLUDE_TESTS=OFF -DLIBCXX_INCLUDE_BENCHMARKS=OFF \
        -DLIBCXXABI_ENABLE_SHARED=OFF -DLIBCXXABI_ENABLE_STATIC=ON -DLIBCXXABI_HAS_PTHREAD_API=ON \
        -DLIBCXXABI_HAS_CXA_THREAD_ATEXIT_IMPL=OFF -DLIBCXXABI_USE_LLVM_UNWINDER=OFF -DLIBCXXABI_INCLUDE_TESTS=OFF \
        > $MD/logs/libcxx-conf.log
    ninja -C $B cxx cxxabi > $MD/logs/libcxx-build.log
    ninja -C $B install-cxx install-cxxabi > $MD/logs/libcxx-install.log
}

step_mesa() {
    sed "s#@DRM@#$DRM#g" $HERE/libdrm_amdgpu.pc.in > $MD/pkgconfig/libdrm_amdgpu.pc
    sed 's/_amdgpu$//' $MD/pkgconfig/libdrm_amdgpu.pc > $MD/pkgconfig/libdrm.pc
    sed -e "s#@MD@#$MD#g; s#@OPENORBIS@#$OPENORBIS#g; s#@KIT@#$KIT#g; s#@DRM@#$DRM#g; s#@LLVM@#$L#g" $HERE/mesa-cross.ini.in > $MD/mesa-ps4-cross.ini
    printf "[binaries]\npython3 = '$MD/venv/Scripts/python.exe'\npython = '$MD/venv/Scripts/python.exe'\n" > $MD/mesa-native.ini
    local B=$MD/build/mesa ID
    ID=$(git -C $MESA rev-parse HEAD | sha1sum | cut -c1-40)
    meson setup $B $MESA -Dbuildtype=release -Db_ndebug=true -Ddefault_library=static -Dvulkan-drivers=amd \
        -Dgallium-drivers=zink -Dplatforms= -Dllvm=disabled -Damd-use-llvm=false -Dopengl=true -Dgles1=disabled \
        -Dgles2=enabled -Dglx=disabled -Degl=disabled -Dgbm=disabled -Dglvnd=disabled -Dzstd=disabled \
        -Dexpat=disabled -Dxmlconfig=disabled -Dvalgrind=disabled -Dlibunwind=disabled -Dlmsensors=disabled \
        -Dbuild-tests=false -Dshader-cache=enabled -Dvulkan-layers= -Dtools= -Dvideo-codecs= -Dspirv-tools=disabled \
        -Dperfetto=false -Dselinux=false -Dgallium-va=disabled -Dgallium-rusticl=false -Dgallium-extra-hud=false \
        -Dps4-gl=true -Dradv-build-id=$ID --cross-file=$MD/mesa-ps4-cross.ini --native-file=$MD/mesa-native.ini \
        > $MD/logs/mesa-conf.log
    ninja -C $B $(tr '\n' ' ' < $HERE/mesa-libs.txt) > $MD/logs/mesa-build.log
}

for s in ${@:-download unpack patch libcxx mesa}; do
    echo "== $s"
    step_$s
done
echo "done: $MD"
