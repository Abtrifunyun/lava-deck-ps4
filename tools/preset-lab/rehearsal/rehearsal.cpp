#include <windows.h>
#include <psapi.h>

#include "../../../src/milkdrop.h"
#include "ps4_gl.h"
#include <GLES3/gl3.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

extern const char *c2d_color_v, *c2d_color_f, *c2d_texture_v, *c2d_texture_f;

static double clock_seconds = 0;
extern "C" double projectm_external_clock(void) { return clock_seconds; }

extern std::atomic<int> flips;

static GLuint compile(GLenum type, const char *source) {
    const std::string text = std::string("#version 100\n") + source;
    const char *pointer = text.c_str();
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &pointer, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(shader, sizeof log, nullptr, log);
        printf("SHADER ERROR: %s\n", log);
    }
    return shader;
}

static GLuint link(const char *v, const char *f) {
    GLuint program = glCreateProgram();
    glAttachShader(program, compile(GL_VERTEX_SHADER, v));
    glAttachShader(program, compile(GL_FRAGMENT_SHADER, f));
    glBindAttribLocation(program, 0, "VertexCoord");
    glBindAttribLocation(program, 1, "COLOR");
    glBindAttribLocation(program, 2, "TexCoord");
    glLinkProgram(program);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    printf("interface shader linked: %d\n", ok);
    return program;
}

struct Vertex {
    float x, y;
    uint8_t color[4];
    float u, v;
};

struct Interface {
    GLuint color, texture, vbo, atlas;

    void start() {
        color = link(c2d_color_v, c2d_color_f);
        texture = link(c2d_texture_v, c2d_texture_f);
        glGenBuffers(1, &vbo);
        std::vector<uint8_t> pixels(256 * 256 * 4, 255);
        for (int i = 0; i < 256 * 256; i++) pixels[i * 4 + 3] = ((i / 8 + i / 2048) & 1) ? 255 : 0;
        glGenTextures(1, &atlas);
        glBindTexture(GL_TEXTURE_2D, atlas);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 256, 256, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    void quad(float x, float y, float w, float h, uint32_t rgba, bool textured) {
        const uint8_t c[4] = {(uint8_t) (rgba >> 24), (uint8_t) (rgba >> 16), (uint8_t) (rgba >> 8), (uint8_t) rgba};
        Vertex v[4] = {{x, y, {}, 0, 0}, {x, y + h, {}, 0, 1}, {x + w, y, {}, 1, 0}, {x + w, y + h, {}, 1, 1}};
        for (auto &p: v) memcpy(p.color, c, 4);
        const float mvp[16] = {2 / 1920.0f, 0, 0, 0, 0, -2 / 1080.0f, 0, 0, 0, 0, 1, 0, -1, 1, 0, 1};
        const GLuint program = textured ? texture : color;
        glUseProgram(program);
        glUniformMatrix4fv(glGetUniformLocation(program, "MVPMatrix"), 1, GL_FALSE, mvp);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof v, v, GL_DYNAMIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *) offsetof(Vertex, x));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), (void *) offsetof(Vertex, color));
        if (textured) {
            glBindTexture(GL_TEXTURE_2D, atlas);
            glEnableVertexAttribArray(2);
            glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void *) offsetof(Vertex, u));
        }
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glDisableVertexAttribArray(0);
        glDisableVertexAttribArray(1);
        glDisableVertexAttribArray(2);
        glDisable(GL_BLEND);
        glBindTexture(GL_TEXTURE_2D, 0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glUseProgram(0);
    }

    void draw(int frame) {
        if (frame % 40 == 0) {
            std::vector<uint8_t> glyph(32 * 32 * 4, (uint8_t) (frame & 255));
            glBindTexture(GL_TEXTURE_2D, atlas);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 64, 64, 32, 32, GL_RGBA, GL_UNSIGNED_BYTE, glyph.data());
            glBindTexture(GL_TEXTURE_2D, 0);
        }
        quad(0, 854, 1920, 226, 0x00000096, false);
        quad(64, 968, 900, 6, 0xaa6effff, false);
        quad(64, 870, 400, 60, 0xffffffff, true);
    }
};

static void save(const char *path) {
    std::vector<uint8_t> pixels(1920 * 1080 * 4);
    glReadPixels(0, 0, 1920, 1080, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    FILE *file = fopen(path, "wb");
    if (!file) return;
    fprintf(file, "P6\n960 540\n255\n");
    for (int y = 1079; y >= 0; y -= 2)
        for (int x = 0; x < 1920; x += 2) fwrite(&pixels[(y * 1920 + x) * 4], 1, 3, file);
    fclose(file);
}

static double megabytes() {
    PROCESS_MEMORY_COUNTERS pmc{};
    GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof pmc);
    return pmc.PagefileUsage / 1048576.0;
}

int main(int argc, char **argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    std::ifstream in(argv[1], std::ios::binary);
    std::vector<char> b((std::istreambuf_iterator<char>(in)), {});
    std::vector<int16_t> audio((b.size() - 44) / 2);
    memcpy(audio.data(), b.data() + 44, audio.size() * 2);
    const int frames = argc > 3 ? atoi(argv[3]) : 1800;
    const int each = argc > 4 ? atoi(argv[4]) : 300;

    printf("STEP initialize\n");
    if (!ps4gl_initialize()) return printf("FAILED %s\n", ps4gl_error()), 1;
    printf("STEP window\n");
    auto *window = ps4gl_create_window(1920, 1080, 0, 0);
    if (!window) return printf("FAILED %s\n", ps4gl_error()), 1;
    printf("STEP context\n");
    auto *context = ps4gl_create_context(window, true, 3, 0, false);
    if (!context) return printf("FAILED %s\n", ps4gl_error()), 1;
    printf("STEP make current\n");
    if (!ps4gl_make_current(context)) return printf("FAILED make current\n"), 1;
    printf("GL %s | %s | %s\n", glGetString(GL_RENDERER), glGetString(GL_VERSION), glGetString(GL_SHADING_LANGUAGE_VERSION));
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    Interface ui{};
    ui.start();
    glViewport(0, 0, 1920, 1080);
    printf("STEP first frames without MilkDrop\n");
    for (int i = 0; i < 4; i++) {
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        ui.draw(i);
        if (i == 3) save("reh_ui.ppm");
        ps4gl_swap_buffers(context);
    }
    printf("STEP MilkDrop\n");
    Milkdrop milkdrop;
    if (!milkdrop.start(1920, 1080, argv[2], ".")) return printf("FAILED milkdrop\n"), 1;
    size_t cursor = 0;
    int errors = 0;
    const auto begin = std::chrono::steady_clock::now();
    for (int f = 0; f < frames; f++) {
        clock_seconds += 1 / 60.0;
        int16_t chunk[735 * 2];
        for (int s = 0; s < 735 * 2; s++) chunk[s] = audio[(cursor + s) % audio.size()];
        cursor += 735 * 2;
        milkdrop.addSamples(chunk, 735);
        glClear(GL_COLOR_BUFFER_BIT);
        milkdrop.render(clock_seconds);
        ui.draw(f);
        while (GLenum e = glGetError()) {
            if (errors++ < 10) printf("GL ERROR 0x%x at frame %d\n", e, f);
        }
        if (f % (frames / 6) == frames / 6 - 1) {
            char name[32];
            snprintf(name, sizeof name, "reh_%d.ppm", f / (frames / 6));
            save(name);
            printf("frame %d, %.0f MB, %d flips\n", f + 1, megabytes(), flips.load());
        }
        ps4gl_swap_buffers(context);
        if (f % each == each - 1) milkdrop.next(f % (each * 2) == each - 1);
    }
    const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
    printf("REHEARSAL DONE: %d frames in %.1f s (%.0f fps), %d flips, %d GL errors\n", frames, took, frames / took,
           flips.load(), errors);
    return 0;
}
