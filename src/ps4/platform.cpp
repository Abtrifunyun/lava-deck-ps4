#include <cstdio>
#include <cstdlib>
#include <sys/stat.h>

#include "ps4_kit.h"
#include "ps4_kit_diag.h"
#include "ps4_vk_wsi.h"

PS4_DIAG_DATA_DIR("/data/spin");

extern "C" void ps4_kit_configure_heap(ps4_kit_heap_options *options) {
    options->log_tag = "spin";
}

extern "C" void *zink_ps4_vk_get_instance_proc_addr(void) {
    return ps4kit::vk_get_instance_proc_addr();
}

extern "C" void _ZTH23_mesa_glapi_tls_Context() {
}

__attribute__((constructor(103))) static void mesaSettings() {
    mkdir("/data/spin", 0777);
    mkdir("/data/spin/shaders", 0777);
    setenv("MESA_SHADER_CACHE_DIR", "/data/spin/shaders", 0);
    setenv("MESA_DISK_CACHE_SINGLE_FILE", "1", 0);
    setenv("MESA_LOG_FILE", "/data/spin/mesa.log", 0);
    setenv("WISP_ZINK_LOG", "0", 0);
}
