#include "milkdrop.h"
#include "save_file.h"
#include "gl_tools.h"

#include <GLES3/gl3.h>
#include <projectM-4/projectM.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <random>

extern "C" {
extern unsigned int projectm_output_framebuffer;
extern float projectm_steer_x, projectm_steer_y, projectm_steer_zoom, projectm_steer_spin;
}

static const double PRESET_SECONDS = 28.0;
static const double BLEND_SECONDS = 3.0;
static const double SETTLE_SECONDS = 6.0;
static const double MEASURE_SECONDS = 4.0;
static const double SLOW_FPS = 36.0;
static const int MAX_WIDTH = 1920;
static const int MAX_HEIGHT = 1080;
static const float STEER_EASE = 0.15f;
static const float STEER_MOVE = 0.025f;
static const float STEER_ZOOM = 0.07f;
static const float STEER_SPIN = 0.06f;

static double milliseconds() {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

static std::string trim(std::string text) {
    while (!text.empty() && (text.back() == '\r' || text.back() == '\n' || text.back() == ' ')) {
        text.pop_back();
    }
    return text;
}

Milkdrop::~Milkdrop() {
    if (pm) {
        projectm_destroy(pm);
    }
}

void Milkdrop::readIndex(const std::string &folder) {
    std::ifstream in(folder + "/presets/index.txt");
    for (std::string line; std::getline(in, line);) {
        line = trim(line);
        auto bar = line.find('|');
        if (bar == std::string::npos) {
            continue;
        }
        presets.push_back({line.substr(0, bar), line.substr(bar + 1)});
    }
}

void Milkdrop::readSlowList() {
    std::ifstream in(slowFile);
    for (std::string line; std::getline(in, line);) {
        line = trim(line);
        if (!line.empty()) {
            slow.insert(line);
        }
    }
}

void Milkdrop::readFavorites() {
    std::set<std::string> known;
    for (const Preset &preset: presets) {
        known.insert(preset.name);
    }
    std::ifstream in(favoritesFile);
    for (std::string line; std::getline(in, line);) {
        line = trim(line);
        if (known.count(line)) {
            favorites.insert(line);
        }
    }
    favoritesOnly = favoritesOnly && !favorites.empty();
}

void Milkdrop::saveFavorites() const {
    const std::string part = favoritesFile + ".part";
    {
        std::ofstream out(part, std::ios::trunc);
        for (const std::string &name: favorites) {
            out << name << "\n";
        }
        out.flush();
        if (!out) {
            printf("Milkdrop: could not save the favorites\n");
            return;
        }
    }
    replaceFile(part, favoritesFile);
}

bool Milkdrop::isFavorite() const {
    return !presets.empty() && favorites.count(presets[playing].name) > 0;
}

void Milkdrop::reorder() {
    shuffle();
    const auto here = std::find(order.begin(), order.end(), playing);
    if (here != order.end()) {
        std::iter_swap(order.begin(), here);
        current = 0;
    } else if (pm && !order.empty()) {
        load(0, true);
    }
}

bool Milkdrop::toggleFavorite() {
    if (presets.empty()) {
        return false;
    }
    const std::string &name = presets[playing].name;
    const bool added = favorites.insert(name).second;
    if (!added) {
        favorites.erase(name);
    }
    saveFavorites();
    if (favoritesOnly) {
        favoritesOnly = !favorites.empty();
        if (added || !favoritesOnly) {
            reorder();
        }
    }
    return added;
}

bool Milkdrop::setFavoritesOnly(bool only) {
    if (!pm) {
        favoritesOnly = only;
        return true;
    }
    if (only && favorites.empty()) {
        return false;
    }
    if (only != favoritesOnly) {
        favoritesOnly = only;
        reorder();
    }
    return true;
}

void Milkdrop::shuffle() {
    order.clear();
    for (size_t i = 0; i < presets.size(); i++) {
        if (favoritesOnly ? favorites.count(presets[i].name) > 0 : !slow.count(presets[i].name)) {
            order.push_back(i);
        }
    }
    if (!favoritesOnly && order.size() < 5) {
        slow.clear();
        order.clear();
        for (size_t i = 0; i < presets.size(); i++) {
            order.push_back(i);
        }
    }
    auto seed = std::chrono::system_clock::now().time_since_epoch().count();
    std::mt19937 engine((unsigned) (seed ^ (seed >> 32)));
    std::shuffle(order.begin(), order.end(), engine);
}

bool Milkdrop::start(int w, int h, const std::string &folder, const std::string &saveFolder) {
    root = folder;
    slowFile = saveFolder + "/slow-presets.txt";
    favoritesFile = saveFolder + "/favorites.txt";
    screenWidth = w;
    screenHeight = h;
    readIndex(folder);
    readSlowList();
    readFavorites();
    printf("Milkdrop: %zu presets, %zu marked slow, %zu favorites%s\n", presets.size(), slow.size(), favorites.size(),
           favoritesOnly ? ", playing only those" : "");

    double begin = milliseconds();
    pm = projectm_create();
    if (!pm) {
        printf("Milkdrop: projectm_create failed\n");
        restoreState();
        return false;
    }
    printf("Milkdrop: projectM ready in %.0f ms\n", milliseconds() - begin);

    const std::string textures = folder + "/textures";
    const char *paths[] = {textures.c_str()};
    projectm_set_texture_search_paths(pm, paths, 1);
    projectm_set_mesh_size(pm, 48, 32);
    projectm_set_fps(pm, 60);
    projectm_set_aspect_correction(pm, true);
    projectm_set_preset_duration(pm, PRESET_SECONDS);
    projectm_set_soft_cut_duration(pm, BLEND_SECONDS);
    projectm_set_hard_cut_enabled(pm, false);
    projectm_set_beat_sensitivity(pm, 1.0f);
    projectm_set_preset_switch_requested_event_callback(pm, onSwitchRequested, this);
    projectm_set_preset_switch_failed_event_callback(pm, onSwitchFailed, this);
    setResolution(std::min(w, MAX_WIDTH), std::min(h, MAX_HEIGHT));
    shuffle();
    if (!order.empty()) {
        load(0, false);
    }
    restoreState();
    return true;
}

bool Milkdrop::Target::make(int w, int h) {
    if (framebuffer) {
        return true;
    }
    width = w;
    height = h;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, w, h);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    printf("Milkdrop: %ix%i target %s\n", w, h, complete ? "ready" : "refused");
    if (!complete) {
        drop();
    }
    return complete;
}

void Milkdrop::Target::drop() {
    if (framebuffer) {
        glDeleteFramebuffers(1, &framebuffer);
        glDeleteTextures(1, &texture);
        framebuffer = texture = 0;
    }
}

static GLuint copyProgram() {
    static const GLuint program = makeScreenProgram("#version 300 es\n"
                                                    "precision highp float;\n"
                                                    "uniform sampler2D image;\n"
                                                    "in vec2 uv;\n"
                                                    "out vec4 color;\n"
                                                    "void main() {\n"
                                                    "    color = vec4(texture(image, uv).rgb, 1.0);\n"
                                                    "}\n", "copy");
    return program;
}

void Milkdrop::Target::drawTo(unsigned int output, int x, int y, int w, int h) const {
    glBindFramebuffer(GL_FRAMEBUFFER, output);
    glViewport(x, y, w, h);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glUseProgram(copyProgram());
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0);
    glBindSampler(0, 0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void Milkdrop::setResolution(int w, int h) {
    width = w;
    height = h;
    target.drop();
    window.drop();
    half.drop();
    if ((w != screenWidth || h != screenHeight) && !target.make(w, h)) {
        width = screenWidth;
        height = screenHeight;
    }
    projectm_set_window_size(pm, (size_t) width, (size_t) height);
    printf("Milkdrop: drawing at %ix%i\n", width, height);
}

void Milkdrop::load(size_t position, bool smooth) {
    if (order.empty()) {
        return;
    }
    current = position % order.size();
    playing = order[current];
    const Preset &preset = presets[playing];
    failed = false;
    double begin = milliseconds();
    projectm_load_preset_file(pm, (root + "/presets/" + preset.file).c_str(), smooth);
    printf("Milkdrop: %s \"%s\": %s in %.0f ms\n", preset.file.c_str(), preset.name.c_str(),
           failed ? "failed" : "loaded", milliseconds() - begin);
    failures = failed ? failures + 1 : 0;
    switchWanted = failed && failures < 8;
    loadedAt = -1;
    windowStart = -1;
}

void Milkdrop::addSamples(const int16_t *stereo, size_t frames) {
    if (pm && frames > 0) {
        projectm_pcm_add_int16(pm, stereo, (unsigned int) frames, PROJECTM_STEREO);
    }
}

void Milkdrop::watchSpeed(double now) {
    const bool gap = lastWatch >= 0 && now - lastWatch > 0.5;
    lastWatch = now;
    if (gap && windowStart >= 0 && windowStart <= now) {
        windowStart = -1;
        return;
    }
    if (loadedAt < 0) {
        loadedAt = now;
        return;
    }
    if (now - loadedAt < SETTLE_SECONDS) {
        return;
    }
    if (windowStart < 0) {
        windowStart = now;
        windowFrames = 0;
        cpuTotal = 0;
        return;
    }
    windowFrames++;
    double elapsed = now - windowStart;
    if (elapsed < MEASURE_SECONDS) {
        return;
    }
    const double fps = windowFrames / elapsed;
    const Preset &preset = presets[playing];
    printf("Milkdrop: %s runs at %.1f fps, %.1f ms of CPU a frame, %ix%i\n", preset.file.c_str(), fps,
           cpuTotal / windowFrames, width, height);
    windowStart = now + 3600;
    if (fps >= SLOW_FPS) {
        slowInARow = 0;
        return;
    }
    slowInARow++;
    if (slowInARow >= 3 && height > 720) {
        printf("Milkdrop: several slow presets in a row, dropping to 720p\n");
        slow.clear();
        std::ofstream(slowFile, std::ios::trunc);
        slowInARow = 0;
        setResolution(1280, 720);
        return;
    }
    slow.insert(preset.name);
    std::ofstream(slowFile, std::ios::app) << preset.name << "\n";
    if (!held) {
        switchWanted = true;
    }
}

void Milkdrop::drawFrame(unsigned int output) {
    projectm_output_framebuffer = output;
    if (switchWanted) {
        switchWanted = false;
        next(true);
    }
    restoreState();
    double begin = milliseconds();
    projectm_opengl_render_frame(pm);
    cpuTotal += milliseconds() - begin;
    if (loadedAt < 0) {
        printf("Milkdrop: first frame took %.0f ms\n", milliseconds() - begin);
    }
}

void Milkdrop::render(double now) {
    if (!pm) {
        return;
    }
    drawFrame(target.framebuffer);
    if (target.framebuffer) {
        target.drawTo(0, 0, 0, screenWidth, screenHeight);
    }
    restoreState();
    watchSpeed(now);
}

void Milkdrop::renderOffscreen(double now) {
    if (!pm) {
        return;
    }
    if ((!target.framebuffer && !window.make(width, height)) || !half.make(width / 2, height / 2)) {
        return;
    }
    const Target &full = target.framebuffer ? target : window;
    drawFrame(full.framebuffer);
    full.drawTo(half.framebuffer, 0, 0, half.width, half.height);
    restoreState();
    watchSpeed(now);
}

void Milkdrop::drawSmall(int x, int y, int w, int h) {
    if (pm && half.framebuffer) {
        half.drawTo(0, x, screenHeight - y - h, w, h);
        restoreState();
    }
}

void Milkdrop::restoreState() const {
    restoreGlState(screenWidth, screenHeight);
}

void Milkdrop::next(bool smooth) {
    if (!pm || order.empty() || (order.size() == 1 && order[0] == playing)) {
        return;
    }
    if (current + 1 >= order.size()) {
        shuffle();
        load(order.size() > 1 && order[0] == playing ? 1 : 0, smooth);
    } else {
        load(current + 1, smooth);
    }
}

void Milkdrop::previous() {
    if (pm && !order.empty() && !(order.size() == 1 && order[0] == playing)) {
        load(current + order.size() - 1, true);
    }
}

static void ease(float &value, float wanted) {
    value += (wanted * std::fabs(wanted) - value) * STEER_EASE;
    if (std::fabs(value) < 0.0005f) {
        value = 0;
    }
}

void Milkdrop::steer(float right, float up, float closer, float spin) {
    ease(steerRight, right);
    ease(steerUp, up);
    ease(steerCloser, closer);
    ease(steerSpin, spin);
    projectm_steer_x = steerRight * STEER_MOVE;
    projectm_steer_y = -steerUp * STEER_MOVE;
    projectm_steer_zoom = std::exp(steerCloser * STEER_ZOOM);
    projectm_steer_spin = -steerSpin * STEER_SPIN;
}

void Milkdrop::toggleHold() {
    held = !held;
    if (pm) {
        projectm_set_preset_locked(pm, held);
    }
}

void Milkdrop::restartSpeedCheck() {
    loadedAt = -1;
    windowStart = -1;
}

std::string Milkdrop::presetName() const {
    return order.empty() ? "" : presets[playing].name;
}

void Milkdrop::onSwitchRequested(bool, void *data) {
    auto *self = (Milkdrop *) data;
    if (!self->held) {
        self->switchWanted = true;
    }
}

void Milkdrop::onSwitchFailed(const char *file, const char *message, void *data) {
    printf("Milkdrop: %s: %s\n", file ? file : "", message ? message : "");
    ((Milkdrop *) data)->failed = true;
}
