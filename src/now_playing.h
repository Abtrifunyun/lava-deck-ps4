#ifndef SPIN_NOW_PLAYING_H
#define SPIN_NOW_PLAYING_H

#include "buttons.h"
#include "cover_view.h"
#include "page.h"

class NowPlaying : public c2d::Rectangle {
public:
    NowPlaying(SpinApp *app, bool views, bool sort);

    void refresh();

    void showView(int view);

    void showSort(const std::string &text);

    void focus() { buttons->focus(last); }

    void focusTop();

    void unfocus();

    bool isFocused() const { return buttons->getFocus() != Control::None; }

    Control onKeys(unsigned int pressed, unsigned int held);

private:
    SpinApp *app;
    const Ui &ui;
    Buttons *buttons;
    VolumeBar *volume;
    Label *title, *artist, *time, *caption;
    c2d::RectangleShape *fill;
    CoverView *cover;
    Control last = Control::Play;
};

#endif
