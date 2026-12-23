#ifndef SPIN_UI_H
#define SPIN_UI_H

#include <string>
#include "theme.h"

class Label : public c2d::Text {
public:
    Label(unsigned int size, c2d::Font *font, float limit) : c2d::Text(" ", size, font), limit(limit) {}

    void show(const std::string &value);

    void setLimit(float value);

    void setLines(int count) { lines = count; }

private:
    std::string wrapped(const std::string &value);

    size_t fitting(const std::string &text, const std::string &suffix);

    std::string shown;
    float limit;
    int lines = 1;
};

class Ui {
public:
    void start(const c2d::Vector2f &size, const std::string &skinFolder);

    Label *text(c2d::C2DObject *parent, FontSize size, const c2d::Color &color, float x, float y, float width = 0,
                c2d::Origin origin = c2d::Origin::TopLeft) const;

    c2d::RectangleShape *box(c2d::C2DObject *parent, const c2d::Color &color, float x, float y, float w, float h) const;

    c2d::Texture *picture(c2d::C2DObject *parent, const std::string &name, float x, float y, float size) const;

    c2d::Font *font = nullptr;
    float s = 1;
    float width = 1280;
    float height = 720;

private:
    std::string skin;
};

std::string clockText(double seconds);

double timeNow();

#endif
