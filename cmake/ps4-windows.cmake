if (DEFINED ENV{OO_PS4_TOOLCHAIN})
    file(TO_CMAKE_PATH "$ENV{OO_PS4_TOOLCHAIN}" _ps4w_oo)
else ()
    set(_ps4w_oo "C:/PS4Dev/OpenOrbis/PS4Toolchain")
endif ()

if (DEFINED ENV{OPENORBIS})
    file(TO_CMAKE_PATH "$ENV{OPENORBIS}" _ps4w_sysroot)
else ()
    set(_ps4w_sysroot "${_ps4w_oo}")
    set(ENV{OPENORBIS} "${_ps4w_sysroot}")
endif ()

if (DEFINED ENV{PS4_LLVM})
    file(TO_CMAKE_PATH "$ENV{PS4_LLVM}" _ps4w_llvm)
else ()
    set(_ps4w_llvm "C:/PS4Dev/llvm")
endif ()

set(PS4W_SYSROOT "${_ps4w_sysroot}" CACHE INTERNAL "")
set(PS4W_TOOLS "${_ps4w_oo}/bin/windows" CACHE INTERNAL "")
set(PS4W_SCRIPTS "${CMAKE_CURRENT_LIST_DIR}" CACHE INTERNAL "")

set(PS4 TRUE)

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_SYSTEM_VERSION 12)
set(CMAKE_CROSSCOMPILING 1)

set(CMAKE_ASM_COMPILER "${_ps4w_llvm}/bin/clang.exe" CACHE FILEPATH "")
set(CMAKE_C_COMPILER "${_ps4w_llvm}/bin/clang.exe" CACHE FILEPATH "")
set(CMAKE_CXX_COMPILER "${_ps4w_llvm}/bin/clang++.exe" CACHE FILEPATH "")
set(CMAKE_LINKER "${_ps4w_llvm}/bin/ld.lld.exe" CACHE FILEPATH "")
set(CMAKE_AR "${_ps4w_llvm}/bin/llvm-ar.exe" CACHE FILEPATH "")
set(CMAKE_RANLIB "${_ps4w_llvm}/bin/llvm-ranlib.exe" CACHE FILEPATH "")
set(CMAKE_STRIP "${_ps4w_llvm}/bin/llvm-strip.exe" CACHE FILEPATH "")

macro(ps4w_reset_linker_wrapper_flag _ps4w_var _ps4w_access _ps4w_value)
    if ("${_ps4w_access}" STREQUAL "MODIFIED_ACCESS" AND NOT "${_ps4w_value}" STREQUAL "")
        set(${_ps4w_var} "")
    endif ()
endmacro()
variable_watch(CMAKE_ASM_LINKER_WRAPPER_FLAG ps4w_reset_linker_wrapper_flag)
variable_watch(CMAKE_C_LINKER_WRAPPER_FLAG ps4w_reset_linker_wrapper_flag)
variable_watch(CMAKE_CXX_LINKER_WRAPPER_FLAG ps4w_reset_linker_wrapper_flag)

set(CMAKE_LIBRARY_ARCHITECTURE x86_64 CACHE INTERNAL "abi")

set(CMAKE_FIND_ROOT_PATH "${_ps4w_sysroot}" "${_ps4w_sysroot}/usr")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM BOTH)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

set(BUILD_SHARED_LIBS OFF CACHE INTERNAL "Shared libs not available")

set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(_ps4w_flags "-target x86_64-pc-freebsd12-elf -D__PS4__ -D__OPENORBIS__ -D__ORBIS__ -DPS4 -D__BSD_VISIBLE -D_BSD_SOURCE -fPIC -funwind-tables -isysroot ${_ps4w_sysroot} -isystem ${_ps4w_sysroot}/include -I${_ps4w_sysroot}/usr/include")
set(CMAKE_ASM_FLAGS_INIT "${_ps4w_flags}")
set(CMAKE_C_FLAGS_INIT "${_ps4w_flags}")
set(CMAKE_CXX_FLAGS_INIT "${_ps4w_flags} -I${_ps4w_sysroot}/include/c++/v1")

set(CMAKE_C_STANDARD_LIBRARIES "-lkernel -lc -lclang_rt.builtins-x86_64 -lSceLibcInternal")
set(CMAKE_CXX_STANDARD_LIBRARIES "${CMAKE_C_STANDARD_LIBRARIES} -lc++")

set(CMAKE_EXE_LINKER_FLAGS_INIT "-m elf_x86_64 -pie --eh-frame-hdr --script ${_ps4w_sysroot}/link.x -L${_ps4w_sysroot}/lib -L${_ps4w_sysroot}/usr/lib")

set(CMAKE_ASM_LINK_EXECUTABLE
        "<CMAKE_LINKER> -o <TARGET> <CMAKE_ASM_LINK_FLAGS> <LINK_FLAGS> --start-group <OBJECTS> <LINK_LIBRARIES> --end-group")
set(CMAKE_C_LINK_EXECUTABLE
        "<CMAKE_LINKER> -o <TARGET> <CMAKE_C_LINK_FLAGS> <LINK_FLAGS> --start-group ${_ps4w_sysroot}/lib/crt1.o ${_ps4w_sysroot}/lib/crti.o <OBJECTS> <LINK_LIBRARIES> ${_ps4w_sysroot}/lib/crtn.o --end-group")
set(CMAKE_CXX_LINK_EXECUTABLE
        "<CMAKE_LINKER> -o <TARGET> <CMAKE_CXX_LINK_FLAGS> <LINK_FLAGS> --start-group ${_ps4w_sysroot}/lib/crt1.o ${_ps4w_sysroot}/lib/crti.o <OBJECTS> <LINK_LIBRARIES> ${_ps4w_sysroot}/lib/crtn.o --end-group")

set(CMAKE_FIND_PACKAGE_PREFER_CONFIG TRUE)

find_program(PKG_CONFIG_EXECUTABLE NAMES pkgconf pkg-config)
set(PKG_CONFIG_ARGN "--static" CACHE STRING "")
set(ENV{PKG_CONFIG_DIR} "")
set(ENV{PKG_CONFIG_PATH} "")
set(ENV{PKG_CONFIG_LIBDIR} "${_ps4w_sysroot}/usr/lib/pkgconfig")
if (_ps4w_sysroot MATCHES "^(.*)/opt/pacbrew/ps4/openorbis$")
    set(ENV{PKG_CONFIG_SYSROOT_DIR} "${CMAKE_MATCH_1}")
else ()
    set(ENV{PKG_CONFIG_SYSROOT_DIR} "")
endif ()

function(add_self project)
    set(AUTH_INFO "000000000000000000000000001C004000FF000000000080000000000000000000000000000000000000008000400040000000000000008000000000000000080040FFFF000000F000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000")
    add_custom_command(
            OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/eboot.bin"
            COMMAND ${CMAKE_COMMAND} -E env "OO_PS4_TOOLCHAIN=${PS4W_SYSROOT}"
            "${PS4W_TOOLS}/create-fself.exe"
            "-in=$<TARGET_FILE:${project}>"
            "-out=${CMAKE_CURRENT_BINARY_DIR}/${project}.oelf"
            "-eboot=${CMAKE_CURRENT_BINARY_DIR}/eboot.bin"
            "-paid=0x3800000000000035"
            "-authinfo=${AUTH_INFO}"
            WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
            DEPENDS "${project}"
            VERBATIM
    )
    add_custom_target("${project}_self" ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/eboot.bin")
endfunction()

function(add_pkg project pkgdir title_id title version)
    string(SUBSTRING "${title}" 0 127 title)

    string(SUBSTRING "${version}" 0 7 verclean)
    string(REGEX MATCH "([0-9]+\\.[0-9]+)" verclean "${verclean}")
    if ("${verclean}" STREQUAL "")
        message(WARNING "The version string '${version}' is not usable on PS4, using '01.00'")
        set(verclean "01.00")
    endif ()

    string(REPLACE "." "0" vercont "${verclean}")
    string(APPEND vercont "00000000")
    string(SUBSTRING "${vercont}" 0 7 vercont)
    set(content_id "IV0001-${title_id}_00-${title_id}${vercont}")
    if (DEFINED PS4_PKG_LABEL)
        set(content_id "IV0001-${title_id}_00-${PS4_PKG_LABEL}")
    endif ()
    set(system_ver 1020)
    if (DEFINED PS4_PKG_SYSTEM_VER)
        set(system_ver ${PS4_PKG_SYSTEM_VER})
    endif ()
    set(PKG_OUT_NAME "${content_id}.pkg" CACHE STRING "ps4 pkg name" FORCE)
    string(REGEX REPLACE "[^A-Za-z0-9]+" "-" friendly "${title}")
    string(REGEX REPLACE "^-+|-+$" "" friendly "${friendly}")
    if ("${friendly}" STREQUAL "")
        set(friendly "${title_id}")
    endif ()
    set(PKG_FRIENDLY_NAME "${friendly}-${verclean}.pkg" CACHE STRING "ps4 pkg copy with a readable name" FORCE)

    set(attribute 0)
    if (${ARGC} GREATER 5)
        set(attribute ${ARGV5})
    endif ()

    set(category "gde")
    if (${ARGC} GREATER 6)
        set(category "${ARGV6}")
    endif ()
    if (DEFINED PS4_PKG_CATEGORY)
        set(category "${PS4_PKG_CATEGORY}")
    endif ()
    if (DEFINED PS4_PKG_ATTRIBUTE)
        set(attribute ${PS4_PKG_ATTRIBUTE})
    endif ()

    set(_env ${CMAKE_COMMAND} -E env DOTNET_ROLL_FORWARD=Major DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=1)
    set(_pkgtool "${PS4W_TOOLS}/PkgTool.Core.exe")
    set(_sfo "${pkgdir}/sce_sys/param.sfo")
    set(_gp4 "${pkgdir}/${project}.gp4")

    add_custom_command(
            OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${project}.pkg.always"
            COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_BINARY_DIR}/eboot.bin" "${pkgdir}/eboot.bin"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${pkgdir}/sce_sys"
            COMMAND ${_env} "${_pkgtool}" sfo_new "${_sfo}"
            COMMAND ${_env} "${_pkgtool}" sfo_setentry "${_sfo}" APP_TYPE --type Integer --maxsize 4 --value 1
            COMMAND ${_env} "${_pkgtool}" sfo_setentry "${_sfo}" APP_VER --type Utf8 --maxsize 8 --value "${verclean}"
            COMMAND ${_env} "${_pkgtool}" sfo_setentry "${_sfo}" ATTRIBUTE --type Integer --maxsize 4 --value ${attribute}
            COMMAND ${_env} "${_pkgtool}" sfo_setentry "${_sfo}" CATEGORY --type Utf8 --maxsize 4 --value "${category}"
            COMMAND ${_env} "${_pkgtool}" sfo_setentry "${_sfo}" FORMAT --type Utf8 --maxsize 4 --value "obs"
            COMMAND ${_env} "${_pkgtool}" sfo_setentry "${_sfo}" CONTENT_ID --type Utf8 --maxsize 48 --value "${content_id}"
            COMMAND ${_env} "${_pkgtool}" sfo_setentry "${_sfo}" DOWNLOAD_DATA_SIZE --type Integer --maxsize 4 --value 0
            COMMAND ${_env} "${_pkgtool}" sfo_setentry "${_sfo}" SYSTEM_VER --type Integer --maxsize 4 --value ${system_ver}
            COMMAND ${_env} "${_pkgtool}" sfo_setentry "${_sfo}" TITLE --type Utf8 --maxsize 128 --value "${title}"
            COMMAND ${_env} "${_pkgtool}" sfo_setentry "${_sfo}" TITLE_ID --type Utf8 --maxsize 12 --value "${title_id}"
            COMMAND ${_env} "${_pkgtool}" sfo_setentry "${_sfo}" VERSION --type Utf8 --maxsize 8 --value "${verclean}"
            COMMAND ${CMAKE_COMMAND} "-DPKGDIR=${pkgdir}" "-DGP4=${_gp4}" "-DCONTENT_ID=${content_id}" "-DCREATE_GP4=${PS4W_TOOLS}/create-gp4.exe" -P "${PS4W_SCRIPTS}/ps4-windows-gp4.cmake"
            COMMAND ${_env} "${_pkgtool}" pkg_build "${_gp4}" "${CMAKE_BINARY_DIR}"
            COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_BINARY_DIR}/${content_id}.pkg" "${CMAKE_BINARY_DIR}/${friendly}-${verclean}.pkg"
            COMMAND ${CMAKE_COMMAND} -E rm -f "${pkgdir}/eboot.bin" "${_sfo}" "${_gp4}"
            WORKING_DIRECTORY "${pkgdir}"
            DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/eboot.bin"
            VERBATIM
    )
    add_custom_target("${project}_pkg" ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/${project}.pkg.always")
endfunction()
