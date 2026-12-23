#include <windows.h>

#include "ps4_vk_wsi.h"
#include <orbis/VideoOut.h>
#include <vulkan/vulkan_core.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "tile_tables.h"

static HMODULE vulkan() {
    static HMODULE module = LoadLibraryA("vulkan-1.dll");
    return module;
}

extern "C" VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vk_icdGetInstanceProcAddr(VkInstance instance, const char *name) {
    static auto get = (PFN_vkGetInstanceProcAddr) (void *) GetProcAddress(vulkan(), "vkGetInstanceProcAddr");
    return get(instance, name);
}

extern "C" VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vk_common_GetDeviceProcAddr(VkDevice device, const char *name) {
    static auto get = (PFN_vkGetDeviceProcAddr) (void *) GetProcAddress(vulkan(), "vkGetDeviceProcAddr");
    return get(device, name);
}

extern "C" void *zink_ps4_vk_get_instance_proc_addr(void) { return ps4kit::vk_get_instance_proc_addr(); }
extern "C" int ac_ps4_submit_flip(int, unsigned, unsigned, int64_t) { return -1; }
extern "C" void ps4_boot_trace(const char *line) { printf("trace: %s\n", line); }

static std::atomic<int64_t> flip_arg{0};
std::atomic<int> flips{0};
static int registered_sets = 0;

struct BufferSet {
    int start = 0, count = 0;
    void *buffers[16] = {};
    OrbisVideoOutBufferAttribute attribute = {};
};
static BufferSet sets[64];
static void *direct[8];
static std::mutex dump_lock;
static std::string stagePresentDump;

void stageDumpNextPresent(const std::string &name) {
    std::lock_guard<std::mutex> lock(dump_lock);
    stagePresentDump = name;
}

static void dumpShown(int buffer) {
    std::lock_guard<std::mutex> lock(dump_lock);
    if (stagePresentDump.empty()) return;
    const BufferSet *set = nullptr;
    for (int i = 0; i < registered_sets && i < 64; i++)
        if (buffer >= sets[i].start && buffer < sets[i].start + sets[i].count) set = &sets[i];
    if (!set) return;
    const auto &a = set->attribute;
    const size_t bytes = a.tmode == 0 ? (size_t) 40 << 20 : (size_t) a.pixelPitch * a.height * 4;
    std::vector<uint8_t> copy(bytes);
    memcpy(copy.data(), set->buffers[buffer - set->start], bytes);
    const uint8_t *base = copy.data();
    const bool bgra = (uint32_t) a.format == 0x80000000u;
    std::vector<uint8_t> rgb((size_t) a.width * a.height * 3);
    for (uint32_t y = 0; y < a.height; y++) {
        for (uint32_t x = 0; x < a.width; x++) {
            const uint8_t *pixel;
            if (a.tmode == 0) {
                const uint32_t qx = x / 4;
                const size_t unit = ((size_t) (y / 128) * (a.pixelPitch / 128) + qx / 32) * 4096 +
                                    (tile_x[qx % 256] ^ tile_y[y % 128]);
                pixel = base + unit * 16 + (x % 4) * 4;
            } else {
                pixel = base + ((size_t) y * a.pixelPitch + x) * 4;
            }
            uint8_t *out = &rgb[((size_t) y * a.width + x) * 3];
            out[0] = pixel[bgra ? 2 : 0];
            out[1] = pixel[1];
            out[2] = pixel[bgra ? 0 : 2];
        }
    }
    if (FILE *file = fopen(stagePresentDump.c_str(), "wb")) {
        fprintf(file, "P6\n%u %u\n255\n", a.width, a.height);
        fwrite(rgb.data(), 1, rgb.size(), file);
        fclose(file);
    }
    printf("SHOWN %s (%s %ux%u pitch %u)\n", stagePresentDump.c_str(), a.tmode == 0 ? "tiled" : "linear", a.width, a.height,
           a.pixelPitch);
    stagePresentDump.clear();
}

extern "C" {
int sceVideoOutOpen(int, int, int, const void *) { return 1; }
int sceVideoOutAddFlipEvent(OrbisKernelEqueue, int, void *) { return 0; }
int sceVideoOutAddVblankEvent(OrbisKernelEqueue, int, void *) { return 0; }
int sceVideoOutGetFlipStatus(int, OrbisVideoOutFlipStatus *status) {
    memset(status, 0, sizeof *status);
    status->flipArg = flip_arg;
    status->num = (uint64_t) flips.load();
    return 0;
}
int sceVideoOutRegisterBuffers(int, int start, void *const *buffers, int count,
                               const OrbisVideoOutBufferAttribute *attribute) {
    for (int i = 0; i < count; i++) {
        if ((uintptr_t) buffers[i] & 0x1fffff) printf("buffer %d is not 2 MiB aligned\n", i);
    }
    if (attribute->tmode == 1 && attribute->width > 1920) return (int) 0x80290001;
    if (registered_sets < 64) {
        BufferSet &set = sets[registered_sets];
        set.start = start;
        set.count = count;
        set.attribute = *attribute;
        for (int i = 0; i < count && i < 16; i++) set.buffers[i] = buffers[i];
    }
    return registered_sets++;
}
int sceVideoOutUnregisterBuffers(int, int) { return 0; }
void sceVideoOutSetBufferAttribute(OrbisVideoOutBufferAttribute *attribute, uint32_t format, uint32_t tiling,
                                   uint32_t aspect, uint32_t width, uint32_t height, uint32_t pitch) {
    memset(attribute, 0, sizeof *attribute);
    attribute->format = (int32_t) format;
    attribute->tmode = (int32_t) tiling;
    attribute->aspect = (int32_t) aspect;
    attribute->width = width;
    attribute->height = height;
    attribute->pixelPitch = pitch;
}
int sceVideoOutGetResolutionStatus(int, OrbisVideoOutResolutionStatus *status) {
    memset(status, 0, sizeof *status);
    const bool big = getenv("STAGE_4K") != nullptr;
    status->width = status->paneWidth = big ? 3840 : 1920;
    status->height = status->paneHeight = big ? 2160 : 1080;
    return 0;
}
int sceKernelIsNeoMode(void) { return getenv("STAGE_PRO") ? 1 : 0; }
size_t sceKernelGetDirectMemorySize(void) { return (size_t) 5 << 30; }
int sceKernelAllocateDirectMemory(off_t, off_t, size_t length, size_t alignment, int, off_t *physical) {
    for (int i = 0; i < 8; i++) {
        if (!direct[i]) {
            direct[i] = _aligned_malloc(length, alignment);
            *physical = i + 1;
            return direct[i] ? 0 : -1;
        }
    }
    return -1;
}
int sceKernelMapDirectMemory(void **address, size_t, int, int, off_t physical, size_t) {
    *address = direct[physical - 1];
    return 0;
}
int sceKernelMunmap(void *, size_t) { return 0; }
int sceKernelReleaseDirectMemory(off_t physical, size_t) {
    _aligned_free(direct[physical - 1]);
    direct[physical - 1] = nullptr;
    return 0;
}
int sceVideoOutSubmitFlip(int, int buffer, uint32_t, int64_t arg) {
    dumpShown(buffer);
    flip_arg = arg;
    flips++;
    return 0;
}
int sceKernelCreateEqueue(OrbisKernelEqueue *queue, const char *) { *queue = 1; return 0; }
int sceKernelWaitEqueue(OrbisKernelEqueue, OrbisKernelEvent *, int, int *out, OrbisKernelUseconds *) { Sleep(1); *out = 1; return 0; }
int sceKernelUsleep(unsigned us) { std::this_thread::sleep_for(std::chrono::microseconds(us)); return 0; }
int sceSystemServiceHideSplashScreen(void) { return 0; }
}
