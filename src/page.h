#ifndef SPIN_PAGE_H
#define SPIN_PAGE_H

#include "cover_view.h"
#include "ui.h"

class SpinApp;

class Screen : public c2d::Rectangle {
public:
    explicit Screen(SpinApp *app);

    virtual void open() {}

    virtual void close() {}

    virtual void refresh(double) {}

    virtual void onKeys(unsigned int pressed, unsigned int held) = 0;

protected:
    SpinApp *app;
    const Ui &ui;
};

class Page : public Screen {
public:
    Page(SpinApp *app, const std::string &location, const std::string &title, bool narrow = false);

protected:
    void setHeader(const std::string &location, const std::string &title, const std::string &info);

    void setCover(const CoverRequest &request);

private:
    const float right;
    Label *location, *title, *info;
    CoverView *cover;
};

class Highlight : public c2d::Rectangle {
public:
    Highlight(const Ui &ui, float width, float height);

    void moveTo(float y, bool animate);

    void setActive(bool active);

private:
    c2d::RectangleShape *strip;
    c2d::TweenPosition *tween;
};

class ScrollBar : public c2d::Rectangle {
public:
    ScrollBar(const Ui &ui, float width, float height);

    void setRange(int index, int count, int visible);

private:
    c2d::RectangleShape *thumb;
};

#endif
