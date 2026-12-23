#include <windows.h>
#include <GLES3/gl3.h>
#include <projectM-4/projectM.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

extern "C" int lab_load_gl(void);
extern "C" unsigned lab_fbo;

static double clock_seconds = 0;
extern "C" double projectm_external_clock(void) { return clock_seconds; }

static bool load_failed;
static std::string load_message;

static void on_failed(const char *, const char *message, void *) {
    load_failed = true;
    load_message = message ? message : "";
}

static double now_ms() {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

static bool make_context() {
    WNDCLASSA wc{};
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = GetModuleHandleA(nullptr);
    wc.lpszClassName = "preset_lab";
    wc.style = CS_OWNDC;
    RegisterClassA(&wc);
    HWND window = CreateWindowA("preset_lab", "preset_lab", WS_OVERLAPPEDWINDOW, 0, 0, 64, 64, nullptr, nullptr,
                                wc.hInstance, nullptr);
    HDC dc = GetDC(window);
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
    if (!create) return false;
    const int attribs[] = {0x2091, 3, 0x2092, 0, 0x9126, 0x4, 0};
    HGLRC es = create(dc, nullptr, attribs);
    if (!es) return false;
    wglMakeCurrent(dc, es);
    return lab_load_gl() == 0;
}

static std::vector<int16_t> read_wav(const char *path) {
    std::ifstream in(path, std::ios::binary);
    std::vector<char> b((std::istreambuf_iterator<char>(in)), {});
    std::vector<int16_t> s;
    if (b.size() > 44) {
        s.resize((b.size() - 44) / 2);
        memcpy(s.data(), b.data() + 44, s.size() * 2);
    }
    return s;
}

static void write_ppm(const std::string &path, const std::vector<uint8_t> &rgba, int w, int h) {
    FILE *f = fopen(path.c_str(), "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    std::vector<uint8_t> row(w * 3);
    for (int y = h - 1; y >= 0; y--) {
        for (int x = 0; x < w; x++)
            for (int c = 0; c < 3; c++) row[x * 3 + c] = rgba[(y * w + x) * 4 + c];
        fwrite(row.data(), 1, row.size(), f);
    }
    fclose(f);
}

int main(int argc, char **argv) {
    if (argc < 8) {
        printf("preset_lab <list.txt> <audio.wav> <textures> <out.csv> <shots dir|-> <width> <height> [seconds] [start]\n");
        return 2;
    }
    std::vector<std::string> presets;
    std::ifstream list(argv[1]);
    for (std::string line; std::getline(list, line);)
        if (!line.empty()) presets.push_back(line);
    auto audio = read_wav(argv[2]);
    const std::string shots = argv[5];
    const int width = atoi(argv[6]), height = atoi(argv[7]);
    const double seconds = argc > 8 ? atof(argv[8]) : 8;
    const size_t start = argc > 9 ? strtoul(argv[9], nullptr, 10) : 0;
    if (audio.empty() || !make_context()) {
        printf("no audio or no OpenGL ES 3 context\n");
        return 1;
    }
    printf("%s | %s\n", glGetString(GL_RENDERER), glGetString(GL_VERSION));
    GLuint color, small_tex, small_fbo;
    glGenTextures(1, &color);
    glBindTexture(GL_TEXTURE_2D, color);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, width, height);
    glGenFramebuffers(1, &lab_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, lab_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
    const int sw = 320, sh = 180;
    glGenTextures(1, &small_tex);
    glBindTexture(GL_TEXTURE_2D, small_tex);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, sw, sh);
    glGenFramebuffers(1, &small_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, small_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, small_tex, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    projectm_handle pm = projectm_create();
    if (!pm) {
        printf("projectm_create failed\n");
        return 1;
    }
    const char *paths[] = {argv[3]};
    projectm_set_texture_search_paths(pm, paths, 1);
    projectm_set_window_size(pm, width, height);
    projectm_set_mesh_size(pm, 48, 32);
    projectm_set_fps(pm, 60);
    projectm_set_aspect_correction(pm, true);
    projectm_set_preset_locked(pm, true);
    projectm_set_preset_switch_failed_event_callback(pm, on_failed, nullptr);

    FILE *csv = fopen(argv[4], start ? "a" : "w");
    if (!start) fprintf(csv, "index,ok,load_ms,first_ms,cpu_ms,frame_ms,luma,dark,bright,motion,detail,color,react,glerr,message,path\n");
    std::vector<uint8_t> pix(sw * sh * 4), prev;
    const int frames = int(seconds * 60);
    for (size_t i = start; i < presets.size(); i++) {
        load_failed = false;
        load_message.clear();
        while (glGetError() != GL_NO_ERROR) {}
        double t0 = now_ms();
        projectm_load_preset_file(pm, presets[i].c_str(), false);
        glFinish();
        double load_ms = now_ms() - t0, first_ms = 0, cpu = 0, whole = 0;
        double luma = 0, dark = 0, bright = 0, motion = 0, detail = 0, chroma = 0;
        std::vector<double> motions, energies;
        int samples = 0, timed = 0, glerr = 0;
        prev.clear();
        size_t cursor = (size_t) (20.0 * 44100) * 2;
        for (int f = 0; f < frames && !load_failed; f++) {
            clock_seconds += 1 / 60.0;
            double energy = 0;
            for (int s = 0; s < 735; s++) {
                double v = audio[(cursor + s * 2) % audio.size()] / 32768.0;
                energy += v * v;
            }
            std::vector<int16_t> chunk(735 * 2);
            for (size_t s = 0; s < chunk.size(); s++) chunk[s] = audio[(cursor + s) % audio.size()];
            cursor += 735 * 2;
            projectm_pcm_add_int16(pm, chunk.data(), 735, PROJECTM_STEREO);
            double a = now_ms();
            projectm_opengl_render_frame(pm);
            double b = now_ms();
            glFinish();
            double c = now_ms();
            if (f == 0) first_ms = c - a;
            if (f > frames / 3) {
                cpu += b - a;
                whole += c - a;
                timed++;
            }
            if (GLenum e = glGetError()) glerr = (int) e;
            if (f > frames / 3 && f % 4 == 0) {
                glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
                glBindFramebuffer(GL_DRAW_FRAMEBUFFER, small_fbo);
                glBlitFramebuffer(0, 0, width, height, 0, 0, sw, sh, GL_COLOR_BUFFER_BIT, GL_LINEAR);
                glBindFramebuffer(GL_READ_FRAMEBUFFER, small_fbo);
                glReadPixels(0, 0, sw, sh, GL_RGBA, GL_UNSIGNED_BYTE, pix.data());
                glBindFramebuffer(GL_FRAMEBUFFER, 0);
                double l = 0, dk = 0, br = 0, mo = 0, de = 0, ch = 0;
                for (int p = 0; p < sw * sh; p++) {
                    int r = pix[p * 4], g = pix[p * 4 + 1], bl = pix[p * 4 + 2];
                    double y = 0.299 * r + 0.587 * g + 0.114 * bl;
                    l += y;
                    dk += y < 12;
                    br += y > 243;
                    ch += std::max({r, g, bl}) - std::min({r, g, bl});
                    if (!prev.empty())
                        mo += std::abs(r - prev[p * 4]) + std::abs(g - prev[p * 4 + 1]) + std::abs(bl - prev[p * 4 + 2]);
                    if (p % sw) {
                        int q = p - 1;
                        de += std::abs(y - (0.299 * pix[q * 4] + 0.587 * pix[q * 4 + 1] + 0.114 * pix[q * 4 + 2]));
                    }
                }
                const double n = sw * sh;
                luma += l / n; dark += dk / n; bright += br / n; detail += de / n; chroma += ch / n;
                if (!prev.empty()) {
                    motion += mo / n / 3;
                    motions.push_back(mo / n / 3);
                    energies.push_back(std::sqrt(energy / 735));
                }
                prev = pix;
                samples++;
            }
            if (shots != "-" && (f == frames * 6 / 10 || f == frames - 1)) {
                char name[64];
                snprintf(name, sizeof name, "/%05zu_%c.ppm", i, f == frames - 1 ? 'b' : 'a');
                if (f % 4 != 0 || f <= frames / 3) {
                    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
                    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, small_fbo);
                    glBlitFramebuffer(0, 0, width, height, 0, 0, sw, sh, GL_COLOR_BUFFER_BIT, GL_LINEAR);
                    glBindFramebuffer(GL_READ_FRAMEBUFFER, small_fbo);
                    glReadPixels(0, 0, sw, sh, GL_RGBA, GL_UNSIGNED_BYTE, pix.data());
                    glBindFramebuffer(GL_FRAMEBUFFER, 0);
                }
                write_ppm(shots + name, pix, sw, sh);
            }
        }
        double react = 0;
        if (motions.size() > 4) {
            double ma = 0, me = 0, sab = 0, saa = 0, see = 0;
            for (size_t k = 0; k < motions.size(); k++) { ma += motions[k]; me += energies[k]; }
            ma /= motions.size(); me /= motions.size();
            for (size_t k = 0; k < motions.size(); k++) {
                sab += (motions[k] - ma) * (energies[k] - me);
                saa += (motions[k] - ma) * (motions[k] - ma);
                see += (energies[k] - me) * (energies[k] - me);
            }
            react = saa > 0 && see > 0 ? sab / std::sqrt(saa * see) : 0;
        }
        const double n = std::max(1, samples), m = std::max(1, timed);
        for (auto &ch : load_message) if (ch == ',' || ch == '\n' || ch == '\r' || ch == '"') ch = ' ';
        fprintf(csv, "%zu,%d,%.1f,%.1f,%.3f,%.3f,%.2f,%.3f,%.3f,%.3f,%.3f,%.2f,%.3f,%d,%s,\"%s\"\n", i, load_failed ? 0 : 1,
                load_ms, first_ms, cpu / m, whole / m, luma / n, dark / n, bright / n, motion / std::max(1.0, n - 1),
                detail / n, chroma / n, react, glerr, load_message.substr(0, 160).c_str(), presets[i].c_str());
        fflush(csv);
    }
    projectm_destroy(pm);
    fclose(csv);
    printf("done %zu\n", presets.size());
    return 0;
}
