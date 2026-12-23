#include <windows.h>
#include <psapi.h>
#include "../../src/milkdrop.h"

#include <GLES3/gl3.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>

extern "C" int lab_load_gl(void);
extern "C" unsigned lab_fbo;
static double clock_seconds = 0;
extern "C" double projectm_external_clock(void) { return clock_seconds; }

static bool make_context() {
    WNDCLASSA wc{};
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.lpszClassName = "soak";
    wc.style = CS_OWNDC;
    RegisterClassA(&wc);
    HWND w = CreateWindowA("soak", "soak", WS_OVERLAPPEDWINDOW, 0, 0, 64, 64, nullptr, nullptr, wc.hInstance, nullptr);
    HDC dc = GetDC(w);
    PIXELFORMATDESCRIPTOR pfd{};
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.cColorBits = 32;
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pfd), &pfd);
    HGLRC basic = wglCreateContext(dc);
    wglMakeCurrent(dc, basic);
    using Create = HGLRC(WINAPI *)(HDC, HGLRC, const int *);
    auto create = (Create) (void *) wglGetProcAddress("wglCreateContextAttribsARB");
    const int attribs[] = {0x2091, 3, 0x2092, 0, 0x9126, 0x4, 0};
    HGLRC es = create ? create(dc, nullptr, attribs) : nullptr;
    return es && wglMakeCurrent(dc, es) && lab_load_gl() == 0;
}

static int state_errors() {
    int bad = 0;
    auto is = [&](GLenum what, GLint want) {
        GLint value = -1;
        glGetIntegerv(what, &value);
        bad += value != want;
    };
    is(GL_CURRENT_PROGRAM, 0);
    is(GL_VERTEX_ARRAY_BINDING, 0);
    is(GL_ARRAY_BUFFER_BINDING, 0);
    is(GL_ELEMENT_ARRAY_BUFFER_BINDING, 0);
    is(GL_ACTIVE_TEXTURE, GL_TEXTURE0);
    is(GL_TEXTURE_BINDING_2D, 0);
    is(GL_SAMPLER_BINDING, 0);
    is(GL_READ_FRAMEBUFFER_BINDING, (GLint) lab_fbo);
    is(GL_DRAW_FRAMEBUFFER_BINDING, (GLint) lab_fbo);
    for (GLenum cap: {GL_BLEND, GL_DEPTH_TEST, GL_CULL_FACE, GL_SCISSOR_TEST, GL_STENCIL_TEST}) bad += glIsEnabled(cap);
    return bad;
}

static double megabytes() {
    PROCESS_MEMORY_COUNTERS pmc{};
    GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof pmc);
    return pmc.PagefileUsage / 1048576.0;
}

int main(int argc, char **argv) {
    std::ifstream in(argv[1], std::ios::binary);
    std::vector<char> b((std::istreambuf_iterator<char>(in)), {});
    std::vector<int16_t> audio((b.size() - 44) / 2);
    memcpy(audio.data(), b.data() + 44, audio.size() * 2);
    const int minutes = argc > 3 ? atoi(argv[3]) : 10;
    const double stretch = argc > 4 ? atof(argv[4]) : 1;
    const int width = 1920, height = 1080;
    if (!make_context()) return 1;
    GLuint color;
    glGenTextures(1, &color);
    glBindTexture(GL_TEXTURE_2D, color);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, width, height);
    glGenFramebuffers(1, &lab_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
    Milkdrop milkdrop;
    if (!milkdrop.start(width, height, argv[2], ".")) return 1;
    size_t cursor = 0;
    int bad = 0, black = 0, checks = 0;
    const double start = megabytes();
    for (int f = 0; f < minutes * 3600; f++) {
        clock_seconds += 1 / 60.0;
        int16_t chunk[735 * 2];
        for (int s = 0; s < 735 * 2; s++) chunk[s] = audio[(cursor + s) % audio.size()];
        cursor += 735 * 2;
        milkdrop.addSamples(chunk, 735);
        glClear(GL_COLOR_BUFFER_BIT);
        milkdrop.render(clock_seconds * stretch);
        bad += state_errors();
        if (f % 900 == 899) milkdrop.next(f % 1800 == 899);
        if (f % 5000 == 4999) milkdrop.previous();
        if (f % 120 == 60) {
            static unsigned char row[1920 * 4];
            long sum = 0;
            for (int y = 60; y < height; y += 120) {
                glReadPixels(0, y, width, 1, GL_RGBA, GL_UNSIGNED_BYTE, row);
                for (int x = 0; x < width * 4; x++) sum += (x & 3) == 3 ? 0 : row[x];
            }
            checks++;
            black += sum < 9 * 1920 * 3 * 2;
        }
        if (f % 3600 == 3599) {
            printf("SOAK minute %d: %.0f MB (start %.0f), %d state errors, %d of %d samples black\n", f / 3600 + 1,
                   megabytes(), start, bad, black, checks);
            fflush(stdout);
        }
    }
    return 0;
}
