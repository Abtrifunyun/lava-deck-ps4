#include "theme.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>

using namespace c2d;

Theme theme;

static bool readColor(const std::string &text, Color &color) {
    if (text.size() != 7 || text[0] != '#' || text.find_first_not_of("0123456789abcdefABCDEF", 1) != std::string::npos) {
        return false;
    }
    const unsigned long value = strtoul(text.c_str() + 1, nullptr, 16);
    color = Color((uint8_t) (value >> 16), (uint8_t) (value >> 8), (uint8_t) value);
    return true;
}

static std::string cutText(const std::string &text, size_t bytes) {
    if (text.size() <= bytes) {
        return text;
    }
    while (bytes > 0 && ((unsigned char) text[bytes] & 0xC0) == 0x80) {
        bytes--;
    }
    return text.substr(0, bytes);
}

bool Theme::read(const std::string &folder) {
    std::ifstream in(folder + "/theme.txt");
    if (!in) {
        return false;
    }
    *this = Theme();
    id = folder.substr(folder.rfind('/') + 1);
    for (std::string line; std::getline(in, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
            line.pop_back();
        }
        const auto equals = line.find('=');
        if (equals == std::string::npos) {
            continue;
        }
        const std::string key = line.substr(0, equals), value = line.substr(equals + 1);
        if (key == "name") {
            name = cutText(value, 60);
        } else if (key == "about") {
            about = cutText(value, 360);
        } else if (key == "supporter") {
            supporter = value == "1";
        } else if (key == "background") {
            readColor(value, background);
        } else if (key == "panel") {
            readColor(value, panel);
        } else if (key == "tile") {
            readColor(value, tile);
        } else if (key == "text") {
            readColor(value, text);
        } else if (key == "soft") {
            readColor(value, soft);
        } else if (key == "dim") {
            readColor(value, dim);
        } else if (key == "accent") {
            readColor(value, accent);
        } else if (key == "motion") {
            motion = value.substr(0, 20);
        } else if (key == "color1" || key == "lava_top") {
            readColor(value, first);
        } else if (key == "color2" || key == "lava_bottom") {
            readColor(value, second);
        } else if (key == "strength" || key == "lava") {
            strength = (float) std::max(0, std::min(100, atoi(value.c_str()))) / 100.0f;
        } else if (key == "picture" && !value.empty() && value.find('/') == std::string::npos) {
            picture = folder + "/" + value;
        }
    }
    if (name.empty()) {
        name = id;
    }
    if (motion.empty() && strength > 0) {
        motion = "lava";
    }
    return true;
}
