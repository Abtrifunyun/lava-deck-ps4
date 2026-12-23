#include <windows.h>
#include <psapi.h>

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include "cross2d/c2d.h"
#define private public
#include "../../../src/spin_app.h"
#include "../../../src/visuals_screen.h"
#include "../../../src/backdrop.h"
#undef private
#include "stage.h"
#include <GLES3/gl3.h>
#include <projectM-4/projectM.h>

#include <chrono>
#include <clocale>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

extern bool stageButtons[32];
void stageDumpNextPresent(const std::string &name);
class SpinApp;
static SpinApp *stageApp = nullptr;
static int W = 1920, H = 1080;
extern Sint16 stageAxes[4];
extern "C" float projectm_steer_x, projectm_steer_y, projectm_steer_zoom, projectm_steer_spin;

static std::string shot;
static FILE *film = nullptr, *video = nullptr;
static bool fakeClock = false, timing = false;
static int extraPaints = 0;
static double fakeNow = 0;
extern "C" double __real__Z7timeNowv();
extern "C" double __wrap__Z7timeNowv() { return fakeClock ? fakeNow : __real__Z7timeNowv(); }
extern "C" unsigned int __real__Z17makeScreenProgramPKcS0_(const char *, const char *);
extern "C" unsigned int __wrap__Z17makeScreenProgramPKcS0_(const char *fragment, const char *name) {
    if (const char *folder = getenv("STAGE_SHADERS")) {
        std::ifstream start(std::string(folder) + "/prelude.glsl"), body(std::string(folder) + "/" + name + ".glsl");
        if (start && body) {
            std::stringstream all;
            all << start.rdbuf() << "\n" << body.rdbuf() << "\nvoid main() {\n    color = vec4(finish(scene(vec2(uv.x * aspect, uv.y))), 1.0);\n}\n";
            return __real__Z17makeScreenProgramPKcS0_(all.str().c_str(), name);
        }
    }
    return __real__Z17makeScreenProgramPKcS0_(fragment, name);
}
static long long swaps = 0;
static int errors = 0;

double stageNow() { return timeNow(); }
extern "C" double projectm_external_clock(void) { return timeNow(); }

extern "C" void __real_ps4gl_swap_buffers(void *context);
extern "C" void __wrap_ps4gl_swap_buffers(void *context) {
    while (GLenum e = glGetError()) {
        if (errors++ < 10) printf("GL ERROR 0x%x\n", e);
    }
    for (int i = 0; i < extraPaints; i++) Backdrop::paint(theme, {0, 0, (float) W, (float) H}, {(float) W, (float) H}, 1);
    if (timing) glFinish();
    if (video) {
        std::vector<uint8_t> pixels((size_t) W * H * 4);
        glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        fwrite(pixels.data(), 1, pixels.size(), video);
        if (FILE *beats = fopen("film_music.txt", "a")) {
            fprintf(beats, "%.3f %.3f\n", stageApp->player->getPulse().level(), stageApp->player->getPulse().kick());
            fclose(beats);
        }
        fakeNow += 1.0 / 60.0;
    }
    if (film && swaps++ % 5 == 0) {
        std::vector<uint8_t> pixels((size_t) W * H * 4), small(640 * 360 * 3);
        glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        const int f = W / 640;
        for (int y = 0; y < 360; y++)
            for (int x = 0; x < 640; x++)
                for (int k = 0; k < 3; k++) {
                    int sum = 0;
                    for (int dy = 0; dy < f; dy++)
                        for (int dx = 0; dx < f; dx++)
                            sum += pixels[((size_t) (H - 1 - (y * f + dy)) * W + x * f + dx) * 4 + k];
                    small[(y * 640 + x) * 3 + k] = (uint8_t) (sum / (f * f));
                }
        fwrite(small.data(), 1, small.size(), film);
    }
    if (!shot.empty()) {
        std::vector<uint8_t> pixels((size_t) W * H * 4), row((size_t) W * 3);
        glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        if (FILE *file = fopen((shot + ".ppm").c_str(), "wb")) {
            fprintf(file, "P6\n%d %d\n255\n", W, H);
            for (int y = H - 1; y >= 0; y--) {
                for (int x = 0; x < W; x++) memcpy(&row[(size_t) x * 3], &pixels[((size_t) y * W + x) * 4], 3);
                fwrite(row.data(), 1, row.size(), file);
            }
            fclose(file);
        }
        if (shot.rfind("tiled_", 0) == 0) stageDumpNextPresent(shot + "_shown.ppm");
        printf("SHOT %s\n", shot.c_str());
        shot.clear();
    }
    __real_ps4gl_swap_buffers(context);
}

static double megabytes() {
    PROCESS_MEMORY_COUNTERS pmc{};
    GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof pmc);
    return (double) pmc.PagefileUsage / 1048576.0;
}

int main(int argc, char **argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    setlocale(LC_CTYPE, ".UTF8");
    if (argc < 2) return 1;
    const std::map<std::string, int> names = {{"cross", 0}, {"circle", 1}, {"square", 2}, {"triangle", 3}, {"options", 4},
                                              {"touchpad", 6}, {"up", 11}, {"down", 12}, {"left", 13}, {"right", 14},
                                              {"l2", 15}, {"r2", 16}, {"l1", 9}, {"r1", 10}};
    PictureSize picture("/data/spin/picture.txt");
    picture.start();
    W = picture.width();
    H = picture.height();
    auto *app = new SpinApp(picture, "/data/spin");
    stageApp = app;
    for (int i = 0; i < 4 && app->isRunning(); i++) app->flip();
    app->startVisuals();

    std::ifstream in(argv[1]);
    int frames = 0, slow = 0, exits = 0, lines = 0;
    const bool stay = getenv("STAGE_STAY") != nullptr;
    auto next = std::chrono::steady_clock::now();
    auto run = [&](double seconds) {
        for (int i = 0; i < (int) (seconds * 60 + 0.5) && app->isRunning(); i++) {
            const auto begin = std::chrono::steady_clock::now();
            app->flip();
            if (!app->running && stay) {
                app->running = true;
                exits++;
            }
            frames++;
            slow += std::chrono::steady_clock::now() - begin > std::chrono::milliseconds(17);
            next = std::max(next + std::chrono::microseconds(16667), std::chrono::steady_clock::now() - std::chrono::milliseconds(30));
            std::this_thread::sleep_until(next);
        }
    };
    for (std::string line; std::getline(in, line) && app->isRunning();) {
        lines++;
        std::istringstream words(line);
        std::string what, value;
        words >> what >> value;
        if (what == "wait") {
            run(std::stod(value));
        } else if (what == "shot") {
            shot = value;
            run(0.02);
        } else if (what == "hold") {
            double seconds = 1;
            words >> seconds;
            stageButtons[names.at(value)] = true;
            run(seconds);
            stageButtons[names.at(value)] = false;
            run(0.05);
        } else if (what == "stick") {
            double amount = 0;
            words >> amount;
            stageAxes[value == "lx" ? 0 : value == "ly" ? 1 : value == "rx" ? 2 : 3] = (Sint16) (amount * 32767);
        } else if (what == "preset") {
            app->milkdrop.held = true;
            for (size_t i = 0; i < app->milkdrop.order.size(); i++)
                if (app->milkdrop.presets[app->milkdrop.order[i]].file == value + ".milk") {
                    app->milkdrop.load(i, false);
                    break;
                }
        } else if (what == "file") {
            app->milkdrop.held = true;
            projectm_load_preset_file(app->milkdrop.pm, value.c_str(), false);
        } else if (what == "filmhd" || what == "bench") {
            double seconds = 6;
            words >> seconds;
            app->screen->setVisibility(c2d::Visibility::Hidden);
            app->rail->setScale(0, 0);
            if (what == "filmhd") {
                fakeNow = __real__Z7timeNowv();
                fakeClock = true;
                video = _popen(("ffmpeg -y -loglevel error -f rawvideo -pix_fmt rgba -s " + std::to_string(W) + "x" + std::to_string(H) + " -r 60 -i - -vf vflip "
                                "-c:v libx264 -preset veryfast -crf 17 -pix_fmt yuv420p " + value + ".mp4").c_str(), "wb");
                run(seconds);
                _pclose(video);
                video = nullptr;
                fakeClock = false;
            } else {
                timing = true;
                const int count = (int) (seconds * 60);
                double ms[2] = {0, 0};
                for (int round = 0; round < 4; round++) {
                    extraPaints = round % 2 == 0 ? 0 : 20;
                    for (int i = 0; i < 20; i++) app->flip();
                    const auto begin = std::chrono::steady_clock::now();
                    for (int i = 0; i < count; i++) app->flip();
                    ms[round % 2] += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count() / count / 2;
                }
                extraPaints = 0;
                timing = false;
                printf("BENCH %s %.3f ms a frame, background %.3f ms\n", value.c_str(), ms[0], (ms[1] - ms[0]) / 20);
            }
            app->rail->setScale(1, 1);
            app->screen->setVisibility(c2d::Visibility::Visible);
        } else if (what == "film") {
            double seconds = 6;
            words >> seconds;
            app->screen->setVisibility(c2d::Visibility::Hidden);
            app->rail->setScale(0, 0);
            film = fopen((value + ".rgb").c_str(), "wb");
            swaps = 0;
            run(seconds);
            fclose(film);
            film = nullptr;
            app->rail->setScale(1, 1);
            app->screen->setVisibility(c2d::Visibility::Visible);
            printf("FILM %s\n", value.c_str());
        } else if (what == "bare") {
            for (c2d::C2DObject *each: app->getChilds())
                if (each != (c2d::C2DObject *) app->backdrop) each->setVisibility(c2d::Visibility::Hidden);
            app->rail->setVisibility(c2d::Visibility::Hidden);
            shot = value;
            for (int i = 0; i < 2; i++) app->C2DRenderer::flip();
            app->screen->setVisibility(c2d::Visibility::Visible);
            run(0.05);
        } else if (what == "away") {
            extern bool stageAway;
            stageAway = value == "1";
            run(0.3);
        } else if (what == "place") {
            printf("PLACE %s: %.1f s, song %s, queue %d of %zu, paused %d\n", value.c_str(), app->player->getPosition(),
                   app->player->getPlayingPath().c_str(), app->player->queueAt, app->player->queue.size(), app->player->isPaused());
        } else if (what == "theme") {
            app->useTheme(value);
            run(0.05);
        } else if (what == "copy") {
            std::string to;
            words >> to;
            std::ifstream from(value, std::ios::binary);
            std::ofstream(to, std::ios::binary) << from.rdbuf();
        } else if (what == "say") {
            printf("SAY %s: bar %.0f, steer %.3f %.3f %.3f %.3f, visual %s, song %s\n", value.c_str(), ((VisualsScreen *) app->visuals)->shown,
                   projectm_steer_x, projectm_steer_y, projectm_steer_zoom, projectm_steer_spin,
                   app->milkdrop.presetName().c_str(), app->player->getTitle().c_str());
            printf("SAY %s: queue %d of %zu, mix %d, shuffle %d, %d favorites, playing one %d, volume %d, paused %d\n", value.c_str(), app->player->queueAt,
                   app->player->queue.size(), app->player->mixAt, app->player->isShuffled(),
                   app->player->getFavorites().count(), app->player->isFavoritePlaying(), app->player->getVolume(), app->player->isPaused());
        } else if (names.count(what)) {
            stageButtons[names.at(what)] = true;
            run(0.05);
            stageButtons[names.at(what)] = false;
            run(0.05);
        } else if (!what.empty()) {
            printf("UNKNOWN %s\n", what.c_str());
        }
    }
    app->stopAudio();
    printf("STAGE DONE: %d frames, %d script lines, %d exits, %d slow, %d GL errors, %.0f MB, still running %d\n", frames,
           lines, exits, slow, errors, megabytes(), app->isRunning());
    return 0;
}
