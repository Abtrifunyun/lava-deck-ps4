source C:/PS4Dev/milkdrop/env.sh
SRC=$MD/src/mesa-26.0.8; B=$MD/build/mesa-pc
printf "[binaries]\nc = 'gcc'\ncpp = 'g++'\npython3 = '$MD/venv/Scripts/python.exe'\npython = '$MD/venv/Scripts/python.exe'\n[built-in options]\nc_args = ['-DPS4GL_REHEARSAL']\ncpp_args = ['-DPS4GL_REHEARSAL']\n" > $MD/mesa-pc.ini
if [ ! -f $B/build.ninja ]; then
meson setup $B $SRC -Dbuildtype=debugoptimized -Db_ndebug=false -Ddefault_library=static -Dvulkan-drivers= -Dgallium-drivers=zink -Dplatforms=windows -Dllvm=disabled -Dopengl=true -Dgles1=disabled -Dgles2=enabled -Degl=disabled -Dgbm=disabled -Dglvnd=disabled -Dzstd=disabled -Dzlib=disabled -Dexpat=disabled -Dxmlconfig=disabled -Dbuild-tests=false -Dshader-cache=disabled -Dvulkan-layers= -Dtools= -Dvideo-codecs= -Dspirv-tools=disabled -Dgallium-va=disabled -Dgallium-d3d12-video=disabled -Dps4-gl=true --native-file=$MD/mesa-pc.ini > $MD/logs/mesa-pc-conf.log 2>&1; echo "meson rc $?"; tail -5 $MD/logs/mesa-pc-conf.log
fi
ninja -C $B -t targets all 2>/dev/null | cut -d: -f1 | tr '\\' '/' | grep '\.a$' | grep -vE "test|gtest|wgl|targets/|libgl-gdi" | sort -u > $B/.libs
wc -l < $B/.libs
ninja -C $B -k 20 $(cat $B/.libs) > $MD/logs/mesa-pc-build.log 2>&1; echo "ninja rc $?"; grep -E "FAILED|error:" $MD/logs/mesa-pc-build.log | head -20 | cut -c1-250; cat $B/.libs
