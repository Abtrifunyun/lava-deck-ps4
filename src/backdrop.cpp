#include "backdrop.h"
#include "backdrop_shaders.h"
#include "gl_tools.h"
#include "lava_sim.h"

#include <GLES3/gl3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

using namespace c2d;

struct Blob {
    float x, size, seconds, phase, top;
};

static const Blob BLOBS[] = {
        {0.30f, 0.062f, 52, 0.10f, 0.86f},
        {0.58f, 0.055f, 44, 0.55f, 0.78f},
        {0.85f, 0.066f, 58, 0.80f, 0.92f},
        {0.15f, 0.098f, 47, 0.30f, 0.86f},
        {0.39f, 0.112f, 61, 0.68f, 0.80f},
        {0.52f, 0.082f, 39, 0.02f, 0.95f},
        {0.69f, 0.104f, 53, 0.42f, 0.84f},
        {0.92f, 0.088f, 42, 0.88f, 0.90f},
};
static const int RISING = sizeof(BLOBS) / sizeof(BLOBS[0]);
static const int COUNT = RISING + 3;
static const double SLOW_FPS = 56;
static const double GRACE_SECONDS = 8;
static const size_t WINDOW_FRAMES = 240;
static float drawScale = 1;
static float musicLevel = 0, musicKick = 0;

void Backdrop::setMusic(float level, float kick) {
    musicLevel = level;
    musicKick = kick;
}

static float ease(double u) {
    return (float) (u * u * (3 - 2 * u));
}

static float waxHeight(const Blob &blob, double now) {
    const double p = std::fmod(now / blob.seconds + blob.phase, 1.0);
    const float pool = -0.06f, under = -0.11f;
    if (p < 0.16) {
        return under + (pool - under) * ease(p / 0.16);
    }
    if (p < 0.52) {
        return pool + (blob.top - pool) * ease((p - 0.16) / 0.36);
    }
    if (p < 0.66) {
        return blob.top + 0.02f * (float) std::sin((p - 0.52) / 0.14 * 3.14159265358979);
    }
    return blob.top + (under - blob.top) * ease((p - 0.66) / 0.34);
}

static float waxSize(const Blob &blob, double now) {
    const double p = std::fmod(now / blob.seconds + blob.phase, 1.0);
    const float grown = p < 0.16 ? 0.6f + 0.4f * ease(p / 0.16) : p > 0.9 ? 1 - 0.4f * ease((p - 0.9) / 0.1) : 1;
    return blob.size * grown * (1 + 0.06f * (float) std::sin(now * 0.31 + blob.phase * 9));
}

static GLuint noiseTexture() {
    static GLuint texture = 0;
    if (texture) {
        return texture;
    }
    std::vector<uint8_t> values(256 * 256 * 4);
    uint32_t state = 0x9e3779b9u;
    for (uint8_t &value: values) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        value = (uint8_t) (state >> 24);
    }
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 256, 256, 0, GL_RGBA, GL_UNSIGNED_BYTE, values.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glBindTexture(GL_TEXTURE_2D, 0);
    return texture;
}

static GLuint copyProgram() {
    static const GLuint program = makeScreenProgram("#version 300 es\n"
                                                    "precision highp float;\n"
                                                    "uniform sampler2D image;\n"
                                                    "in vec2 uv;\n"
                                                    "out vec4 color;\n"
                                                    "void main() {\n"
                                                    "    color = vec4(texture(image, uv).rgb, 1.0);\n"
                                                    "}\n", "backdrop copy");
    return program;
}

static GLuint programFor(const std::string &motion) {
    static std::map<std::string, GLuint> made;
    const auto known = made.find(motion);
    if (known != made.end()) {
        return known->second;
    }
    const auto body = BACKDROP_MOTIONS.find(motion);
    const GLuint program = body == BACKDROP_MOTIONS.end()
                           ? 0 : makeScreenProgram((std::string(BACKDROP_START) + body->second + BACKDROP_END).c_str(),
                                                   motion.c_str());
    made[motion] = program;
    return program;
}

Backdrop::Backdrop(const Vector2f &size) : Rectangle(size) {
    born = timeNow();
    drawScale = 1;
    auto *base = new RectangleShape(size);
    base->setFillColor(theme.background);
    Backdrop::add(base);
    if (theme.picture.empty()) {
        return;
    }
    auto *picture = new C2DTexture(theme.picture);
    const Vector2i pixels = picture->getTextureSize();
    if (pixels.x <= 0 || pixels.y <= 0) {
        delete picture;
        return;
    }
    const float scale = std::max(size.x / (float) pixels.x, size.y / (float) pixels.y);
    picture->setScale(scale, scale);
    picture->setOrigin(Origin::Center);
    picture->setPosition(size.x / 2, size.y / 2);
    Backdrop::add(picture);
}

static void setColor(GLuint program, const char *name, const Color &color) {
    glUniform3f(glGetUniformLocation(program, name), (float) color.r / 255, (float) color.g / 255, (float) color.b / 255);
}

void Backdrop::paint(const Theme &look, const FloatRect &area, const Vector2f &screen, float calm,
                     unsigned int framebuffer) {
    const GLuint program = look.motion.empty() || look.strength <= 0 ? 0 : programFor(look.motion);
    if (!program || area.width <= 0 || area.height <= 0) {
        return;
    }
    const float aspect = area.width / area.height;
    const double now = timeNow();
    float places[COUNT * 3], stretch[COUNT];
    static const double start = now;
    for (int i = 0; i < RISING; i++) {
        const Blob &blob = BLOBS[i];
        const float y = waxHeight(blob, now);
        const float speed = (waxHeight(blob, now + 0.05) - waxHeight(blob, now - 0.05)) / 0.1f;
        places[i * 3] = (blob.x + 0.022f * (float) std::sin(now * 0.11 + blob.phase * 12)) * aspect;
        places[i * 3 + 1] = y;
        places[i * 3 + 2] = waxSize(blob, now);
        stretch[i] = std::max(-1.0f, std::min(1.0f, speed / 0.07f));
    }
    for (int i = 0; i < 3; i++) {
        places[(RISING + i) * 3] = (0.18f + 0.32f * (float) i) * aspect;
        places[(RISING + i) * 3 + 1] = -0.05f + 0.012f * (float) std::sin(now * 0.17 + i * 2);
        places[(RISING + i) * 3 + 2] = 0.2f + 0.014f * (float) std::sin(now * 0.2 + i * 2);
        stretch[RISING + i] = 0;
    }
    const bool fluid = look.motion == "lava" && LavaSim::advance(now, musicLevel, musicKick);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glViewport((int) area.left, (int) (screen.y - area.top - area.height), (int) area.width, (int) area.height);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glUseProgram(program);
    glBindVertexArray(0);
    glUniform3fv(glGetUniformLocation(program, "blobs"), COUNT, places);
    glUniform1fv(glGetUniformLocation(program, "stretch"), COUNT, stretch);
    setColor(program, "back", look.background);
    setColor(program, "first", look.first);
    setColor(program, "second", look.second);
    glUniform1f(glGetUniformLocation(program, "time"), (float) std::fmod(now - start, 21600.0));
    glUniform1f(glGetUniformLocation(program, "aspect"), aspect);
    glUniform1f(glGetUniformLocation(program, "strength"), look.strength);
    glUniform1f(glGetUniformLocation(program, "calm"), calm);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, noiseTexture());
    glUniform1i(glGetUniformLocation(program, "noiseTex"), 0);
    glUniform1f(glGetUniformLocation(program, "simReady"), fluid ? 1.0f : 0.0f);
    glUniform2f(glGetUniformLocation(program, "music"), musicLevel, musicKick);
    if (fluid) {
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, LavaSim::texture());
        glUniform1i(glGetUniformLocation(program, "fieldTex"), 1);
        glActiveTexture(GL_TEXTURE0);
    }
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    restoreGlState((int) screen.x, (int) screen.y);
}

void Backdrop::watchSpeed(double now) {
    const double gap = now - lastFrame;
    lastFrame = now;
    if (gap > 0.5 || now - born < GRACE_SECONDS) {
        gaps.clear();
        return;
    }
    gaps.push_back((float) gap);
    if (gaps.size() < WINDOW_FRAMES) {
        return;
    }
    std::sort(gaps.begin(), gaps.end());
    const size_t kept = gaps.size() - gaps.size() / 10;
    double total = 0;
    for (size_t i = 0; i < kept; i++) {
        total += gaps[i];
    }
    const double fps = (double) kept / total;
    gaps.clear();
    slowWindows = fps < SLOW_FPS ? slowWindows + 1 : 0;
    if (slowWindows >= 2 && drawScale > 0.5f) {
        slowWindows = 0;
        drawScale -= 0.25f;
        printf("Backdrop: %.1f fps without hitches, drawing %s at %.0f%% size from now on\n", fps, theme.id.c_str(),
               drawScale * 100);
    }
}

void Backdrop::drawScaled() {
    static GLuint framebuffer = 0, texture = 0;
    static int width = 0, height = 0;
    const int wantWidth = (int) (getSize().x * drawScale), wantHeight = (int) (getSize().y * drawScale);
    if (wantWidth != width || wantHeight != height) {
        if (framebuffer) {
            glDeleteFramebuffers(1, &framebuffer);
            glDeleteTextures(1, &texture);
        }
        width = wantWidth;
        height = wantHeight;
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, width, height);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &framebuffer);
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            printf("Backdrop: smaller target refused, staying at full size\n");
            drawScale = 1;
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glDeleteFramebuffers(1, &framebuffer);
            glDeleteTextures(1, &texture);
            framebuffer = texture = 0;
            width = height = 0;
        }
        restoreGlState((int) getSize().x, (int) getSize().y);
        if (drawScale >= 1) {
            return;
        }
    }
    paint(theme, {0, 0, (float) width, (float) height}, {(float) width, (float) height}, 1, framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, (int) getSize().x, (int) getSize().y);
    glUseProgram(copyProgram());
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0);
    glBindSampler(0, 0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glUniform1i(glGetUniformLocation(copyProgram(), "image"), 0);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    restoreGlState((int) getSize().x, (int) getSize().y);
}

void Backdrop::onDraw(Transform &transform, bool draw) {
    Rectangle::onDraw(transform, draw);
    if (!draw || theme.motion.empty() || theme.strength <= 0) {
        return;
    }
    watchSpeed(timeNow());
    if (drawScale < 1) {
        drawScaled();
    } else {
        paint(theme, {0, 0, getSize().x, getSize().y}, getSize(), 1);
    }
}
