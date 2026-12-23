#pragma once
#include <cstddef>
#include <sys/types.h>
#include <cstdint>

typedef int64_t OrbisKernelEqueue;
typedef uint32_t OrbisKernelUseconds;
struct OrbisKernelEvent { int64_t data[8]; };
struct OrbisVideoOutBufferAttribute {
    int32_t format;
    int32_t tmode;
    int32_t aspect;
    uint32_t width;
    uint32_t height;
    uint32_t pixelPitch;
    uint64_t reserved[2];
};
struct OrbisVideoOutResolutionStatus {
    uint32_t width;
    uint32_t height;
    uint32_t paneWidth;
    uint32_t paneHeight;
    uint64_t refreshRate;
    float screenSize;
    uint16_t flags;
    uint16_t reserved0;
    uint32_t reserved1[3];
};
#define ORBIS_KERNEL_WC_GARLIC 3
#define ORBIS_KERNEL_PROT_CPU_RW 3
#define ORBIS_KERNEL_PROT_GPU_RW 0x30
struct OrbisVideoOutFlipStatus {
    uint64_t num;
    uint64_t ptime;
    uint64_t stime;
    int64_t flipArg;
    uint64_t reserved[2];
    int32_t numGpuFlipPending;
    int32_t numFlipPending;
    int32_t currentBuffer;
    uint32_t reserved1;
};
enum { ORBIS_VIDEO_OUT_FLIP_VSYNC = 1, ORBIS_VIDEO_OUT_FLIP_HSYNC = 2 };
enum { ORBIS_VIDEO_OUT_TILING_MODE_LINEAR = 1 };
#define ORBIS_VIDEO_OUT_PIXEL_FORMAT_A8B8G8R8_SRGB 0x80002200u

extern "C" {
int sceVideoOutOpen(int, int, int, const void *);
int sceVideoOutAddFlipEvent(OrbisKernelEqueue, int, void *);
int sceVideoOutAddVblankEvent(OrbisKernelEqueue, int, void *);
int sceVideoOutGetFlipStatus(int, OrbisVideoOutFlipStatus *);
int sceVideoOutRegisterBuffers(int, int, void *const *, int, const OrbisVideoOutBufferAttribute *);
int sceVideoOutUnregisterBuffers(int, int);
void sceVideoOutSetBufferAttribute(OrbisVideoOutBufferAttribute *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
int sceVideoOutSubmitFlip(int, int, uint32_t, int64_t);
int sceKernelCreateEqueue(OrbisKernelEqueue *, const char *);
int sceKernelWaitEqueue(OrbisKernelEqueue, OrbisKernelEvent *, int, int *, OrbisKernelUseconds *);
int sceKernelUsleep(unsigned);
int sceSystemServiceHideSplashScreen(void);
int sceVideoOutGetResolutionStatus(int, OrbisVideoOutResolutionStatus *);
int sceKernelIsNeoMode(void);
size_t sceKernelGetDirectMemorySize(void);
int sceKernelAllocateDirectMemory(off_t, off_t, size_t, size_t, int, off_t *);
int sceKernelMapDirectMemory(void **, size_t, int, int, off_t, size_t);
int sceKernelMunmap(void *, size_t);
int sceKernelReleaseDirectMemory(off_t, size_t);
}
