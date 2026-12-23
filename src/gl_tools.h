#ifndef SPIN_GL_TOOLS_H
#define SPIN_GL_TOOLS_H

unsigned int makeScreenProgram(const char *fragment, const char *name);

void restoreGlState(int width, int height);

#endif
