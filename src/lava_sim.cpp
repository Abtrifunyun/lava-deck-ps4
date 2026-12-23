#include "lava_sim.h"
#include "gl_tools.h"

#include <GLES3/gl3.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static const int WIDE = 256;
static const int TALL = 128;
static const int LEVELS = 9;
static const int JACOBI = 40;
static const double STEP = 1.0 / 60.0;
static const double SPEED = 1.6;
static const float POOL = 0.12f;

static const char *HEAD = "#version 300 es\n"
                          "precision highp float;\n"
                          "in vec2 uv;\n"
                          "out vec4 color;\n"
                          "uniform vec2 size;\n"
                          "ivec2 cell(int dx, int dy) {\n"
                          "    return clamp(ivec2(gl_FragCoord.xy) + ivec2(dx, dy), ivec2(0), ivec2(size) - 1);\n"
                          "}\n";

static const char *ADVECT = "uniform sampler2D state;\n"
                            "uniform float dt;\n"
                            "void main() {\n"
                            "    vec4 s = texelFetch(state, cell(0, 0), 0);\n"
                            "    color = textureLod(state, uv - s.xy * dt / size, 0.0);\n"
                            "}\n";

static const char *FORCE = "uniform sampler2D before, moved;\n"
                           "uniform float dt, now, target;\n"
                           "uniform vec2 music;\n"
                           "const float BUOY = 88.0, DAMP = 0.8, SHARP = 16.0, HEAT = 1.8, COOL = 0.15, LOW = 0.25;\n"
                           "const float TDIFF = 0.15, VDIFF = 0.2, PDIFF = 0.22, NEUTRAL = 0.53, GAIN = 30.0, WIDTH = 0.1;\n"
                           "const float BASS_HEAT = 0.8, KICK_LIFT = 45.0;\n"
                           "float pulse(float spot, float period, float phase) {\n"
                           "    float on = pow(max(0.0, sin(6.2831853 * now / period + phase)), 4.0);\n"
                           "    float away = (uv.x - spot - 0.04 * sin(now * 0.05 + phase)) / WIDTH;\n"
                           "    return on * exp(-away * away);\n"
                           "}\n"
                           "void main() {\n"
                           "    vec4 c = texelFetch(moved, cell(0, 0), 0);\n"
                           "    vec4 n = 0.25 * (texelFetch(moved, cell(1, 0), 0) + texelFetch(moved, cell(-1, 0), 0) +\n"
                           "                     texelFetch(moved, cell(0, 1), 0) + texelFetch(moved, cell(0, -1), 0));\n"
                           "    vec2 vel = c.xy + VDIFF * (n.xy - c.xy);\n"
                           "    float phi = c.z + PDIFF * (n.z - c.z);\n"
                           "    float temp = c.w + TDIFF * (n.w - c.w);\n"
                           "    float mean = textureLod(before, vec2(0.5), 8.0).z;\n"
                           "    float theta = clamp(0.5 + GAIN * (mean - target) / target, 0.25, 0.75);\n"
                           "    phi = clamp(phi + dt * SHARP * phi * (1.0 - phi) * (phi - theta), 0.0, 1.0);\n"
                                                      "    float heat = (pulse(0.32, 31.0, 0.0) + pulse(0.55, 23.0, 2.1) + pulse(0.72, 37.0, 4.0)) * (1.0 + BASS_HEAT * music.x) * exp(-uv.y / 0.06);\n"
                           "    temp += dt * HEAT * heat * (1.0 - temp);\n"
                           "    float top = clamp((uv.y - 0.86) / 0.12, 0.0, 1.0);\n"
                           "    temp += dt * COOL * (LOW + 3.5 * top * top) * (0.42 - 0.14 * uv.y - temp) * (1.0 - 0.75 * phi);\n"
                           "    vel.y += dt * BUOY * phi * (temp - NEUTRAL);\n"
                           "    vel.y += dt * KICK_LIFT * music.y * phi * smoothstep(0.5, 0.62, temp) * (1.0 - smoothstep(0.22, 0.45, uv.y));\n"
                           "    vel *= 1.0 - DAMP * dt;\n"
                           "    ivec2 at = ivec2(gl_FragCoord.xy);\n"
                           "    if (at.x == 0 || at.x == int(size.x) - 1) vel.x = 0.0;\n"
                           "    if (at.y == 0 || at.y == int(size.y) - 1) vel.y = 0.0;\n"
                           "    color = vec4(vel, phi, temp);\n"
                           "}\n";

static const char *DIVERGE = "uniform sampler2D state;\n"
                             "void main() {\n"
                             "    float r = texelFetch(state, cell(1, 0), 0).x, l = texelFetch(state, cell(-1, 0), 0).x;\n"
                             "    float t = texelFetch(state, cell(0, 1), 0).y, b = texelFetch(state, cell(0, -1), 0).y;\n"
                             "    color = vec4(0.5 * (r - l + t - b), 0.0, 0.0, 1.0);\n"
                             "}\n";

static const char *JACOBI_PASS = "uniform sampler2D pressure, divergence;\n"
                                 "void main() {\n"
                                 "    float sum = texelFetch(pressure, cell(1, 0), 0).x + texelFetch(pressure, cell(-1, 0), 0).x +\n"
                                 "                texelFetch(pressure, cell(0, 1), 0).x + texelFetch(pressure, cell(0, -1), 0).x;\n"
                                 "    color = vec4(0.25 * (sum - texelFetch(divergence, cell(0, 0), 0).x), 0.0, 0.0, 1.0);\n"
                                 "}\n";

static const char *PROJECT = "uniform sampler2D state, pressure;\n"
                             "void main() {\n"
                             "    vec4 s = texelFetch(state, cell(0, 0), 0);\n"
                             "    s.x -= 0.5 * (texelFetch(pressure, cell(1, 0), 0).x - texelFetch(pressure, cell(-1, 0), 0).x);\n"
                             "    s.y -= 0.5 * (texelFetch(pressure, cell(0, 1), 0).x - texelFetch(pressure, cell(0, -1), 0).x);\n"
                             "    ivec2 at = ivec2(gl_FragCoord.xy);\n"
                             "    if (at.x == 0 || at.x == int(size.x) - 1) s.x = 0.0;\n"
                             "    if (at.y == 0 || at.y == int(size.y) - 1) s.y = 0.0;\n"
                             "    color = s;\n"
                             "}\n";

namespace {
    struct Target {
        GLuint texture = 0, framebuffer = 0;
    };

    struct Sim {
        bool tried = false, ready = false;
        Target state, moved, forced, divergence, pressure[2];
        GLuint advect = 0, force = 0, diverge = 0, jacobi = 0, project = 0;
        float target = 0;
        double clock = -1, time = 0;
        float level = 0, kick = 0;
        int flip = 0;
    };

    Sim sim;
}

static bool hasExtension(const char *name) {
    GLint count = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &count);
    for (GLint i = 0; i < count; i++) {
        const char *each = (const char *) glGetStringi(GL_EXTENSIONS, (GLuint) i);
        if (each && std::strcmp(each, name) == 0) {
            return true;
        }
    }
    return false;
}

static bool makeTarget(Target &target, GLenum format, int levels, GLenum filter, const void *pixels, GLenum type) {
    glGenTextures(1, &target.texture);
    glBindTexture(GL_TEXTURE_2D, target.texture);
    glTexStorage2D(GL_TEXTURE_2D, levels, format, WIDE, TALL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, levels > 1 ? GL_LINEAR_MIPMAP_NEAREST : filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    if (pixels) {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, WIDE, TALL, format == GL_R16F ? GL_RED : GL_RGBA, type, pixels);
    }
    glGenFramebuffers(1, &target.framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, target.framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target.texture, 0);
    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        printf("Lava: a %dx%d float target is not usable (%x)\n", WIDE, TALL, status);
        return false;
    }
    if (!pixels) {
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    return true;
}

static std::vector<float> startingWax() {
    struct Drop {
        float x, y, r, heat;
    };
    static const Drop drops[] = {{84, 58, 10, 0.72f}, {178, 96, 8, 0.36f}, {212, 34, 6, 0.6f}};
    std::vector<float> pixels((size_t) WIDE * TALL * 4);
    double total = 0;
    for (int y = 0; y < TALL; y++) {
        for (int x = 0; x < WIDE; x++) {
            const float cx = (float) x + 0.5f, cy = (float) y + 0.5f;
            float wax = std::fmin(1.0f, std::fmax(0.0f, POOL * TALL - cy + 0.5f));
            float heat = 0.42f - 0.14f * cy / TALL;
            for (const Drop &drop: drops) {
                const float away = std::hypot(cx - drop.x, cy - drop.y);
                const float inside = std::fmin(1.0f, std::fmax(0.0f, (drop.r - away) / 3 + 0.5f));
                if (inside > 0) {
                    wax = std::fmax(wax, inside);
                    heat = heat + (drop.heat - heat) * inside;
                }
            }
            float *p = &pixels[((size_t) y * WIDE + x) * 4];
            p[0] = 0;
            p[1] = 0;
            p[2] = wax;
            p[3] = heat;
            total += wax;
        }
    }
    sim.target = (float) (total / ((double) WIDE * TALL));
    return pixels;
}

static void setup() {
    sim.tried = true;
    GLfloat clear[4];
    glGetFloatv(GL_COLOR_CLEAR_VALUE, clear);
    if (!hasExtension("GL_EXT_color_buffer_float") && !hasExtension("GL_EXT_color_buffer_half_float")) {
        printf("Lava: no float render targets, drawing the blobs instead of simulating them\n");
        return;
    }
    const std::vector<float> start = startingWax();
    bool fine = makeTarget(sim.state, GL_RGBA16F, LEVELS, GL_LINEAR, start.data(), GL_FLOAT) &&
                makeTarget(sim.moved, GL_RGBA16F, 1, GL_LINEAR, nullptr, GL_FLOAT) &&
                makeTarget(sim.forced, GL_RGBA16F, 1, GL_NEAREST, nullptr, GL_FLOAT) &&
                makeTarget(sim.divergence, GL_R16F, 1, GL_NEAREST, nullptr, GL_FLOAT) &&
                makeTarget(sim.pressure[0], GL_R16F, 1, GL_NEAREST, nullptr, GL_FLOAT) &&
                makeTarget(sim.pressure[1], GL_R16F, 1, GL_NEAREST, nullptr, GL_FLOAT);
    if (fine) {
        glBindTexture(GL_TEXTURE_2D, sim.state.texture);
        glGenerateMipmap(GL_TEXTURE_2D);
        const std::string head = HEAD;
        sim.advect = makeScreenProgram((head + ADVECT).c_str(), "lava advect");
        sim.force = makeScreenProgram((head + FORCE).c_str(), "lava force");
        sim.diverge = makeScreenProgram((head + DIVERGE).c_str(), "lava divergence");
        sim.jacobi = makeScreenProgram((head + JACOBI_PASS).c_str(), "lava pressure");
        sim.project = makeScreenProgram((head + PROJECT).c_str(), "lava project");
        fine = sim.advect && sim.force && sim.diverge && sim.jacobi && sim.project;
    }
    glClearColor(clear[0], clear[1], clear[2], clear[3]);
    sim.ready = fine;
    printf("Lava: fluid simulation %s, %dx%d cells, %.1f%% wax\n", fine ? "ready" : "failed", WIDE, TALL, sim.target * 100);
}

static void use(GLuint program, const Target &into) {
    glBindFramebuffer(GL_FRAMEBUFFER, into.framebuffer);
    glUseProgram(program);
    glUniform2f(glGetUniformLocation(program, "size"), (float) WIDE, (float) TALL);
}

static void bind(GLuint program, int unit, const char *name, const Target &from) {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, from.texture);
    glUniform1i(glGetUniformLocation(program, name), unit);
}

static void draw() {
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

static void unbind() {
    for (int unit = 1; unit >= 0; unit--) {
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
}

static void stepOnce() {
    sim.time = std::fmod(sim.time + STEP * SPEED, 21600.0);
    use(sim.advect, sim.moved);
    bind(sim.advect, 0, "state", sim.state);
    glUniform1f(glGetUniformLocation(sim.advect, "dt"), (float) (STEP * SPEED));
    draw();
    unbind();

    use(sim.force, sim.forced);
    bind(sim.force, 0, "before", sim.state);
    bind(sim.force, 1, "moved", sim.moved);
    glUniform1f(glGetUniformLocation(sim.force, "dt"), (float) (STEP * SPEED));
    glUniform1f(glGetUniformLocation(sim.force, "now"), (float) sim.time);
    glUniform1f(glGetUniformLocation(sim.force, "target"), sim.target);
    glUniform2f(glGetUniformLocation(sim.force, "music"), sim.level, sim.kick);
    draw();
    unbind();

    use(sim.diverge, sim.divergence);
    bind(sim.diverge, 0, "state", sim.forced);
    draw();
    unbind();

    for (int i = 0; i < JACOBI; i++) {
        use(sim.jacobi, sim.pressure[1 - sim.flip]);
        bind(sim.jacobi, 0, "pressure", sim.pressure[sim.flip]);
        bind(sim.jacobi, 1, "divergence", sim.divergence);
        draw();
        unbind();
        sim.flip = 1 - sim.flip;
    }

    use(sim.project, sim.state);
    bind(sim.project, 0, "state", sim.forced);
    bind(sim.project, 1, "pressure", sim.pressure[sim.flip]);
    draw();
    unbind();

    glBindTexture(GL_TEXTURE_2D, sim.state.texture);
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
}

bool LavaSim::advance(double now, float level, float kick) {
    sim.level = level;
    sim.kick = kick;
    if (!sim.tried) {
        setup();
    }
    if (!sim.ready) {
        return false;
    }
    if (sim.clock < 0 || now - sim.clock > 0.25) {
        sim.clock = now - STEP;
    }
    int steps = 0;
    while (now - sim.clock >= STEP * 0.999 && steps < 2) {
        sim.clock += STEP;
        steps++;
    }
    if (steps == 0) {
        return true;
    }
    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glViewport(0, 0, WIDE, TALL);
    for (int i = 0; i < steps; i++) {
        stepOnce();
    }
    return true;
}

unsigned int LavaSim::texture() {
    return sim.ready ? sim.state.texture : 0;
}
