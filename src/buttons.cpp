#include "buttons.h"

#include <algorithm>
#include <cmath>

using namespace c2d;

Buttons::Buttons(const Ui &u, float width, float height) : Rectangle(Vector2f{width * u.s, height * u.s}), ui(u) {
}

void Buttons::addIcon(int row, Control id, float x, float y, const char *icon, const char *other) {
    auto *box = ui.box(this, THEME_TILE, x, y, ICON_W, ICON_H);
    buttons.push_back({id, row, x, ICON_W, box, ui.picture(this, icon, x + ICON_W / 2, y + ICON_H / 2, 22),
                       other ? ui.picture(this, other, x + ICON_W / 2, y + ICON_H / 2, 22) : nullptr, nullptr, false});
    refreshLook(buttons.back());
}

void Buttons::addText(int row, Control id, float x, float y, float width, float height, const std::string &text) {
    auto *box = ui.box(this, THEME_TILE, x, y, width, height);
    auto *label = ui.text(this, Small, THEME_TEXT, x + width / 2, y + height / 2, width - 16, Origin::Center);
    label->show(text);
    buttons.push_back({id, row, x, width, box, nullptr, nullptr, label, false});
    refreshLook(buttons.back());
}

void Buttons::addFrame(int row, Control id, float x, float y, float width, float height) {
    buttons.push_back({id, row, x, width, ui.box(this, THEME_ACCENT, x - 4, y - 4, width + 8, height + 8), nullptr, nullptr,
                       nullptr, false});
    refreshLook(buttons.back());
}

Buttons::Button *Buttons::find(Control id) {
    for (Button &button: buttons) {
        if (button.id == id) {
            return &button;
        }
    }
    return nullptr;
}

void Buttons::setText(Control id, const std::string &text) {
    if (Button *button = find(id)) {
        button->label->show(text);
    }
}

void Buttons::setOn(Control id, bool on) {
    Button *button = find(id);
    if (button && button->on != on) {
        button->on = on;
        refreshLook(*button);
    }
}

void Buttons::refreshLook(const Button &button) const {
    const bool focus = button.id == focused;
    if (!button.icon && !button.label) {
        button.box->setVisibility(focus ? Visibility::Visible : Visibility::Hidden);
        return;
    }
    const Color ink = focus ? THEME_BG : button.on ? THEME_ACCENT : THEME_TEXT;
    button.box->setFillColor(focus ? THEME_ACCENT : THEME_TILE);
    if (button.label) {
        button.label->setFillColor(ink);
    }
    if (button.icon) {
        const bool second = button.other && button.on;
        button.icon->setFillColor(ink);
        button.icon->setVisibility(second ? Visibility::Hidden : Visibility::Visible);
        if (button.other) {
            button.other->setFillColor(ink);
            button.other->setVisibility(second ? Visibility::Visible : Visibility::Hidden);
        }
    }
}

void Buttons::focus(Control id) {
    if (id == focused) {
        return;
    }
    focused = id;
    for (const Button &button: buttons) {
        refreshLook(button);
    }
}

bool Buttons::move(unsigned int held) {
    const Button *from = find(focused);
    if (!from) {
        return false;
    }
    const Button *best = nullptr;
    const float center = from->x + from->width / 2;
    const bool sideways = held & (Input::Key::Left | Input::Key::Right);
    const int way = held & (Input::Key::Left | Input::Key::Up) ? -1 : 1;
    float bestScore = 1e9f;
    for (const Button &button: buttons) {
        const float apart = button.x + button.width / 2 - center;
        const int rows = (button.row - from->row) * way;
        if (sideways ? button.row != from->row || apart * (float) way <= 0 : rows <= 0) {
            continue;
        }
        const float score = sideways ? std::fabs(apart) : (float) rows * 10000 + std::fabs(apart);
        if (score < bestScore) {
            bestScore = score;
            best = &button;
        }
    }
    if (best) {
        focus(best->id);
    }
    return best != nullptr;
}

VolumeBar::VolumeBar(const Ui &u, float x, float y, float w)
        : Rectangle(Vector2f{w * u.s, Buttons::ICON_H * u.s}), ui(u), width(w) {
    VolumeBar::setPosition(x * ui.s, y * ui.s);
    label = ui.text(this, Small, THEME_SOFT, w / 2, 12, w, Origin::Center);
    ui.box(this, THEME_TILE, 0, 30, w, 6);
    fill = ui.box(this, THEME_ACCENT, 0, 30, 1, 6);
}

void VolumeBar::show(int volume) {
    label->show(volume > 0 ? "Volume " + std::to_string(volume) + "%" : "Muted");
    fill->setVisibility(volume > 0 ? Visibility::Visible : Visibility::Hidden);
    fill->setSize(std::max(1.0f, width * (float) volume / 100 * ui.s), 6 * ui.s);
}
