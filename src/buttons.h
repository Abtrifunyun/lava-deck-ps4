#ifndef SPIN_BUTTONS_H
#define SPIN_BUTTONS_H

#include <vector>
#include "ui.h"

enum class Control {
    None,
    Leave,
    Artists,
    Albums,
    Folders,
    Sort,
    FullScreen,
    Shuffle,
    Previous,
    Play,
    Next,
    Favorite,
    Quieter,
    Louder,
    LastVisual,
    NextVisual,
    LikeVisual,
    OnlyLiked,
    KeepVisual
};

class Buttons : public c2d::Rectangle {
public:
    static constexpr float ICON_W = 60;
    static constexpr float ICON_H = 44;

    Buttons(const Ui &ui, float width, float height);

    void addIcon(int row, Control id, float x, float y, const char *icon, const char *other = nullptr);

    void addText(int row, Control id, float x, float y, float width, float height, const std::string &text);

    void addFrame(int row, Control id, float x, float y, float width, float height);

    void setText(Control id, const std::string &text);

    void setOn(Control id, bool on);

    void focus(Control id);

    void unfocus() { focus(Control::None); }

    Control getFocus() const { return focused; }

    Control first() const { return buttons.empty() ? Control::None : buttons.front().id; }

    bool move(unsigned int held);

private:
    struct Button {
        Control id;
        int row;
        float x, width;
        c2d::RectangleShape *box;
        c2d::Texture *icon, *other;
        Label *label;
        bool on;
    };

    Button *find(Control id);

    void refreshLook(const Button &button) const;

    const Ui &ui;
    std::vector<Button> buttons;
    Control focused = Control::None;
};

class VolumeBar : public c2d::Rectangle {
public:
    VolumeBar(const Ui &ui, float x, float y, float width);

    void show(int volume);

private:
    const Ui &ui;
    const float width;
    Label *label;
    c2d::RectangleShape *fill;
};

#endif
