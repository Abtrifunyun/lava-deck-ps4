import os

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCE = os.path.join(HERE, "backdrops")
TARGET = os.path.join(HERE, "..", "src", "backdrop_shaders.h")


def quoted(text):
    lines = text.replace("\r\n", "\n").rstrip("\n").split("\n")
    return "\n".join('        "' + line.replace("\\", "\\\\").replace('"', '\\"') + '\\n"' for line in lines)


def main():
    names = sorted(f[:-5] for f in os.listdir(SOURCE) if f.endswith(".glsl") and f != "prelude.glsl")
    with open(os.path.join(SOURCE, "prelude.glsl"), encoding="utf-8") as f:
        prelude = f.read()
    out = ["#ifndef SPIN_BACKDROP_SHADERS_H", "#define SPIN_BACKDROP_SHADERS_H", "", "#include <map>", "#include <string>", "",
           "static const char *BACKDROP_START =", quoted(prelude) + ";", "",
           "static const char *BACKDROP_END = \"void main() {\\n    color = vec4(finish(scene(vec2(uv.x * aspect, uv.y))), 1.0);\\n}\\n\";", "",
           "static const std::map<std::string, const char *> BACKDROP_MOTIONS = {"]
    for name in names:
        with open(os.path.join(SOURCE, name + ".glsl"), encoding="utf-8") as f:
            out.append('        {"' + name + '",\n' + quoted(f.read()) + "},")
    out += ["};", "", "#endif", ""]
    with open(TARGET, "w", encoding="utf-8", newline="\r\n") as f:
        f.write("\n".join(out))
    print("wrote", os.path.normpath(TARGET), "with", ", ".join(names))


if __name__ == "__main__":
    main()
