#ifndef SPIN_KEYBOARD_H
#define SPIN_KEYBOARD_H

#include <vector>
#include "ui.h"

class Keyboard : public c2d::Rectangle {
public:
    static constexpr float KEY_H = 46;

    Keyboard(const Ui &ui, float width, const std::string &action);

    void setAction(const std::string &text);

    void setFocus(bool on);

    void home();

    bool move(unsigned int held);

    bool type(unsigned int pressed, unsigned int held, std::string &text, bool &done);

    static float height() { return (KEY_H + 6) * 7 - 6; }

private:
    struct Key {
        std::string text;
        int row;
        float x, width;
        c2d::RectangleShape *box;
        Label *label;
    };

    void add(const std::string &text, int row, float x, float width);

    void refreshLook();

    const Ui &ui;
    std::vector<Key> keys;
    int at = 0;
    bool focused = true;
};

#endif
