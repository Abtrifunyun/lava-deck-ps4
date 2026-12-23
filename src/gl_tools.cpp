#include "gl_tools.h"

#include <GLES3/gl3.h>
#include <cstdio>

static GLuint compile(GLenum type, const char *source, const char *name) {
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint compiled = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (!compiled) {
        char message[512] = "";
        glGetShaderInfoLog(shader, sizeof(message), nullptr, message);
        printf("Graphics: %s shader: %s\n", name, message);
    }
    return shader;
}

unsigned int makeScreenProgram(const char *fragment, const char *name) {
    const GLuint program = glCreateProgram();
    glAttachShader(program, compile(GL_VERTEX_SHADER, "#version 300 es\n"
                                                      "out vec2 uv;\n"
                                                      "void main() {\n"
                                                      "    uv = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1));\n"
                                                      "    gl_Position = vec4(uv * 2.0 - 1.0, 0.0, 1.0);\n"
                                                      "}\n", name));
    glAttachShader(program, compile(GL_FRAGMENT_SHADER, fragment, name));
    glLinkProgram(program);
    GLint linked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    printf("Graphics: %s shader %s\n", name, linked ? "ready" : "failed");
    return linked ? program : 0;
}

void restoreGlState(int width, int height) {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glUseProgram(0);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    for (int unit = 15; unit >= 0; unit--) {
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindSampler(unit, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
        glBindTexture(GL_TEXTURE_3D, 0);
    }
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_FALSE);
    glLineWidth(1.0f);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    while (glGetError() != GL_NO_ERROR) {
    }
}
