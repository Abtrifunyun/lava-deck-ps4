import re
import sys

header, out = sys.argv[1], sys.argv[2]
text = open(header, encoding="utf-8").read()
decls = re.findall(r"GL_APICALL\s+(.+?)\s*GL_APIENTRY\s+(gl\w+)\s*\((.*?)\);", text, re.S)
lines = ["#include <windows.h>", "#include <stdio.h>", "#include <GLES3/gl3.h>", "unsigned lab_fbo = 0;"]
names = []
for ret, name, args in decls:
    ret, args = ret.strip(), " ".join(args.split())
    params = [] if args in ("void", "") else [a.strip() for a in re.split(r",(?![^(]*\))", args)]
    call = ", ".join(re.search(r"(\w+)\s*(\[\d*\])?$", p).group(1) for p in params)
    lines.append(f"static {ret} (GL_APIENTRY *p_{name})({args});")
    body = f"p_{name}({call});"
    if ret != "void":
        body = "return " + body
    if name == "glBindFramebuffer":
        body = "if (framebuffer == 0) framebuffer = lab_fbo; " + body
    if name == "glDrawBuffers":
        body = "GLenum color0 = GL_COLOR_ATTACHMENT0; if (n == 1 && bufs[0] == GL_BACK) bufs = &color0; " + body
    lines.append(f"{ret} GL_APIENTRY {name}({args}) {{ {body} }}")
    names.append(name)
lines.append("int lab_load_gl(void) { HMODULE m = GetModuleHandleA(\"opengl32.dll\"); int missing = 0;")
for n in names:
    lines.append(f"  p_{n} = (void *) wglGetProcAddress(\"{n}\"); if (!p_{n}) p_{n} = (void *) GetProcAddress(m, \"{n}\");"
                 f" if (!p_{n}) {{ printf(\"missing {n}\\n\"); missing++; }}")
lines.append("  return missing; }")
open(out, "w").write("\n".join(lines) + "\n")
print(len(names), "functions")
