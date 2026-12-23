#include "ui.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>

using namespace c2d;

void Label::show(const std::string &value) {
    if (value == shown) {
        return;
    }
    shown = value;
    if (lines > 1 && limit > 0 && !value.empty()) {
        setString(wrapped(value));
        return;
    }
    setString(value.empty() ? " " : value);
    if (limit <= 0 || getLocalBounds().width <= limit) {
        return;
    }
    size_t low = 0, high = value.size();
    while (low < high) {
        const size_t middle = (low + high + 1) / 2;
        setString(value.substr(0, middle) + "...");
        if (getLocalBounds().width <= limit) {
            low = middle;
        } else {
            high = middle - 1;
        }
    }
    while (low > 0 && ((unsigned char) value[low] & 0xC0) == 0x80) {
        low--;
    }
    while (low > 0 && value[low - 1] == ' ') {
        low--;
    }
    setString(value.substr(0, low) + "...");
}

size_t Label::fitting(const std::string &text, const std::string &suffix) {
    size_t low = 0, high = text.size();
    while (low < high) {
        const size_t middle = (low + high + 1) / 2;
        setString(text.substr(0, middle) + suffix);
        if (getLocalBounds().width <= limit) {
            low = middle;
        } else {
            high = middle - 1;
        }
    }
    while (low > 0 && low < text.size() && ((unsigned char) text[low] & 0xC0) == 0x80) {
        low--;
    }
    return low;
}

std::string Label::wrapped(const std::string &value) {
    std::vector<std::string> words;
    for (size_t at = 0; at < value.size();) {
        size_t end = value.find(' ', at);
        if (end == std::string::npos) {
            end = value.size();
        }
        if (end > at) {
            words.push_back(value.substr(at, end - at));
        }
        at = end + 1;
    }
    std::string done, line;
    int count = 1;
    for (size_t i = 0; i < words.size(); i++) {
        const std::string tried = line.empty() ? words[i] : line + " " + words[i];
        setString(tried);
        if (getLocalBounds().width <= limit) {
            line = tried;
            continue;
        }
        std::string rest = words[i];
        if (line.empty()) {
            size_t cut = fitting(words[i], "");
            if (cut == 0) {
                cut = 1;
                while (cut < words[i].size() && ((unsigned char) words[i][cut] & 0xC0) == 0x80) {
                    cut++;
                }
            }
            line = words[i].substr(0, cut);
            rest = words[i].substr(cut);
        }
        if (count == lines) {
            for (;;) {
                setString(line + "...");
                if (getLocalBounds().width <= limit) {
                    break;
                }
                const size_t space = line.rfind(' ');
                if (space == std::string::npos) {
                    line = line.substr(0, fitting(line, "..."));
                    break;
                }
                line.erase(space);
            }
            return done + line + "...";
        }
        done += line + "\n";
        line.clear();
        count++;
        if (!rest.empty()) {
            words[i] = rest;
            i--;
        }
    }
    return done + line;
}

void Label::setLimit(float value) {
    if (value != limit) {
        limit = value;
        const std::string text = shown;
        shown += " ";
        show(text);
    }
}

void Ui::start(const Vector2f &size, const std::string &skinFolder) {
    skin = skinFolder;
    s = size.y / 720.0f;
    width = size.x / s;
    height = size.y / s;
    font = new Font();
    font->loadFromFile(skin + "font.ttf");
    font->setFilter(Texture::Filter::Point);
    font->setOffset({0, -4.0f});
}

Label *Ui::text(C2DObject *parent, FontSize size, const Color &color, float x, float y, float limit, Origin origin) const {
    auto *label = new Label((unsigned int) ((float) size * s), font, limit * s);
    label->setFillColor(color);
    label->setOrigin(origin);
    label->setPosition(x * s, y * s);
    parent->add(label);
    return label;
}

RectangleShape *Ui::box(C2DObject *parent, const Color &color, float x, float y, float w, float h) const {
    auto *shape = new RectangleShape(Vector2f{w * s, h * s});
    shape->setPosition(x * s, y * s);
    shape->setFillColor(color);
    parent->add(shape);
    return shape;
}

Texture *Ui::picture(C2DObject *parent, const std::string &name, float x, float y, float size) const {
    auto *texture = new C2DTexture(skin + name);
    const Vector2i pixels = texture->getTextureSize();
    if (pixels.x > 0 && pixels.y > 0) {
        const float scale = size * s / (float) std::max(pixels.x, pixels.y);
        texture->setScale(scale, scale);
    }
    texture->setOrigin(Origin::Center);
    texture->setPosition(x * s, y * s);
    parent->add(texture);
    return texture;
}

std::string clockText(double seconds) {
    char text[32];
    const int total = std::max(0, (int) seconds);
    if (total >= 3600) {
        snprintf(text, sizeof(text), "%d:%02d:%02d", total / 3600, total / 60 % 60, total % 60);
    } else {
        snprintf(text, sizeof(text), "%d:%02d", total / 60, total % 60);
    }
    return text;
}

double timeNow() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}
