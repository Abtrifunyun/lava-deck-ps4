set(KIT ${CMAKE_SOURCE_DIR}/third_party/ps4-kit)
set(SYSROOT ${PS4W_SYSROOT})

set(KIT_CRT1 ${CMAKE_BINARY_DIR}/ps4-crt1-malloc-replace.o)
execute_process(
        COMMAND ${CMAKE_C_COMPILER} -target x86_64-pc-freebsd12-elf -c ${KIT}/runtime/ps4_crt1.S -o ${KIT_CRT1}
        RESULT_VARIABLE _crt1)
if (NOT _crt1 EQUAL 0)
    message(FATAL_ERROR "assembling ps4_crt1.S failed")
endif ()
foreach (_lang C CXX)
    string(REPLACE "${SYSROOT}/lib/crt1.o" "${KIT_CRT1}" CMAKE_${_lang}_LINK_EXECUTABLE "${CMAKE_${_lang}_LINK_EXECUTABLE}")
    if (NOT CMAKE_${_lang}_LINK_EXECUTABLE MATCHES "ps4-crt1-malloc-replace")
        message(FATAL_ERROR "crt1.o not found in the ${_lang} link rule")
    endif ()
endforeach ()

file(READ ${SYSROOT}/link.x _link)
string(REPLACE "*(.init_array);" "KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*))); KEEP(*(.init_array));" _link "${_link}")
foreach (_rule ".data" ".tdata" ".tbss")
    string(REPLACE "*(${_rule})" "*(${_rule} ${_rule}.*)" _link "${_link}")
endforeach ()
if (NOT _link MATCHES "SORT_BY_INIT_PRIORITY" OR NOT _link MATCHES "\\.tbss\\.\\*")
    message(FATAL_ERROR "unexpected link.x")
endif ()
set(KIT_LINK_SCRIPT ${CMAKE_BINARY_DIR}/ps4-link.x)
file(WRITE ${KIT_LINK_SCRIPT} "${_link}")
string(REPLACE "${SYSROOT}/link.x" "${KIT_LINK_SCRIPT}" CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS}")
if (NOT CMAKE_EXE_LINKER_FLAGS MATCHES "ps4-link.x")
    message(FATAL_ERROR "link script not replaced")
endif ()

set(KIT_WRAPS malloc free calloc realloc memalign __memalign malloc_usable_size pthread_once mmap clock_gettime
        pthread_create exit munmap mprotect sceKernelMunmap sceKernelMprotect sceKernelMtypeprotect getaddrinfo
        open close stat lstat mkdir rmdir unlink rename access getcwd chdir fchdir fstatat openat unlinkat fchmodat
        utimensat realpath readlink statvfs fstatvfs)
set(KIT_STDIO_WRAPS vfprintf vprintf fprintf printf fputs puts fputc putc putchar fwrite fflush perror)
set(KIT_UNDEFINED ${KIT_STDIO_WRAPS} openat fstatat unlinkat fchdir fchmodat getcwd realpath utimensat malloc_usable_size)

file(GLOB KIT_RUNTIME ${KIT}/runtime/*.cpp ${KIT}/runtime/*.c)
add_library(ps4kit_runtime OBJECT ${KIT_RUNTIME})
target_include_directories(ps4kit_runtime PUBLIC ${KIT}/runtime ${KIT}/gpu)
target_compile_features(ps4kit_runtime PRIVATE cxx_std_20)
target_compile_options(ps4kit_runtime PRIVATE -O2 -w)

add_library(mesa_gles INTERFACE)
target_include_directories(mesa_gles INTERFACE ${SPIN_MESA_SRC}/include ${SPIN_MESA_SRC}/src/gallium/frontends/ps4)
target_compile_definitions(mesa_gles INTERFACE GL_GLES_PROTOTYPES=1 GL_GLEXT_PROTOTYPES=1)
add_library(OpenGL::GLES3 ALIAS mesa_gles)

set(MESA_RADV
        src/amd/vulkan/libvulkan_radeon.a src/amd/common/libamd_common.a src/amd/compiler/libaco.a
        src/amd/addrlib/libaddrlib.a src/vulkan/util/libvulkan_util.a src/compiler/spirv/libvtn.a
        src/compiler/nir/libnir.a src/compiler/libcompiler.a src/util/libmesa_util.a src/util/libmesa_util_simd.a
        src/util/libmesa_util_clflush.a src/util/libmesa_util_clflushopt.a src/util/libparson.a
        src/util/libxmlconfig.a src/util/blake3/libblake3.a src/c11/impl/libmesa_util_c11.a)
set(MESA_GL
        src/gallium/frontends/ps4/libps4gl.a src/gallium/drivers/zink/libzink.a src/gallium/auxiliary/libgallium.a
        src/mesa/libmesa.a src/mesa/libmesa_sse41.a src/mesa/glapi/glapi/libglapi_bridge.a
        src/mesa/glapi/shared-glapi/libglapi.a src/compiler/glsl/libglsl.a src/compiler/glsl/glcpp/libglcpp.a)
list(TRANSFORM MESA_RADV PREPEND ${SPIN_MESA_BUILD}/)
list(TRANSFORM MESA_GL PREPEND ${SPIN_MESA_BUILD}/)

function(spin_link_ps4 target)
    target_link_libraries(${target} PRIVATE ps4kit_runtime)
    foreach (_fn ${KIT_WRAPS} ${KIT_STDIO_WRAPS})
        target_link_options(${target} PRIVATE --wrap=${_fn})
    endforeach ()
    foreach (_fn ${KIT_UNDEFINED})
        target_link_options(${target} PRIVATE --undefined=${_fn})
    endforeach ()
    target_link_options(${target} PRIVATE --no-dependent-libraries --error-limit=200 --as-needed)
    target_link_libraries(${target} PRIVATE --whole-archive ${MESA_RADV} --no-whole-archive ${MESA_GL}
            SceVideoOut SceSystemService SceSysmodule SceNet)
endfunction()
