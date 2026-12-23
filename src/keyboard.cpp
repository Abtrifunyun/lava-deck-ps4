#include "keyboard.h"

#include <cctype>
#include <cmath>

using namespace c2d;

static const size_t LONGEST = 40;
static const char *const ROWS[6] = {"ABCDEFG", "HIJKLMN", "OPQRSTU", "VWXYZ'&", "1234567", "890-.,!"};

Keyboard::Keyboard(const Ui &u, float width, const std::string &action) : Rectangle(Vector2f{width * u.s, height() * u.s}), ui(u) {
    const float step = (width + 6) / 7;
    for (int row = 0; row < 6; row++) {
        for (int i = 0; i < 7; i++) {
            add(std::string(1, ROWS[row][i]), row, step * (float) i, step - 6);
        }
    }
    add("Space", 6, 0, step * 3 - 6);
    add("Delete", 6, step * 3, step * 2 - 6);
    add(action, 6, step * 5, step * 2 - 6);
    refreshLook();
}

void Keyboard::add(const std::string &text, int row, float x, float width) {
    const float y = (KEY_H + 6) * (float) row;
    Key key{text, row, x, width, ui.box(this, THEME_TILE, x, y, width, KEY_H), nullptr};
    key.label = ui.text(this, Medium, THEME_TEXT, x + width / 2, y + KEY_H / 2, width - 8, Origin::Center);
    key.label->show(text);
    keys.push_back(key);
}

void Keyboard::refreshLook() {
    for (size_t i = 0; i < keys.size(); i++) {
        const bool here = focused && (int) i == at;
        keys[i].box->setFillColor(here ? THEME_ACCENT : THEME_TILE);
        keys[i].label->setFillColor(here ? THEME_BG : THEME_TEXT);
    }
}

void Keyboard::setAction(const std::string &text) {
    keys.back().label->show(text);
}

void Keyboard::setFocus(bool on) {
    focused = on;
    refreshLook();
}

void Keyboard::home() {
    at = 0;
    refreshLook();
}

bool Keyboard::move(unsigned int held) {
    const Key &from = keys[(size_t) at];
    if (held & (Input::Key::Left | Input::Key::Right)) {
        const int next = at + (held & Input::Key::Right ? 1 : -1);
        if (next < 0 || next >= (int) keys.size() || keys[(size_t) next].row != from.row) {
            return false;
        }
        at = next;
    } else if (held & (Input::Key::Up | Input::Key::Down)) {
        const int row = (from.row + (held & Input::Key::Down ? 1 : 6)) % 7;
        const float middle = from.x + from.width / 2;
        float best = 1e9f;
        for (size_t i = 0; i < keys.size(); i++) {
            const float far = std::fabs(keys[i].x + keys[i].width / 2 - middle);
            const bool under = middle >= keys[i].x && middle <= keys[i].x + keys[i].width;
            if (keys[i].row == row && (under ? 0 : far) < best) {
                best = under ? 0 : far;
                at = (int) i;
            }
        }
    }
    refreshLook();
    return true;
}

static void removeLast(std::string &text) {
    while (!text.empty() && ((unsigned char) text.back() & 0xC0) == 0x80) {
        text.pop_back();
    }
    if (!text.empty()) {
        text.pop_back();
    }
}

bool Keyboard::type(unsigned int pressed, unsigned int held, std::string &text, bool &done) {
    const std::string before = text;
    const int count = (int) keys.size();
    if (pressed & Input::Key::Fire3) {
        removeLast(text);
    } else if (pressed & Input::Key::Fire4) {
        text += text.empty() || text.back() == ' ' ? "" : " ";
    } else if (at == count - 2 && (held & Input::Key::Fire1)) {
        removeLast(text);
    } else if (pressed & Input::Key::Fire1) {
        if (at == count - 1) {
            done = true;
        } else if (at == count - 3) {
            text += text.empty() || text.back() == ' ' ? "" : " ";
        } else if (text.size() < LONGEST) {
            const char key = keys[(size_t) at].text[0];
            text += text.empty() || text.back() == ' ' ? key : (char) std::tolower((unsigned char) key);
        }
    }
    return text != before;
}
