#ifndef SPIN_VISUALS_SCREEN_H
#define SPIN_VISUALS_SCREEN_H

#include "buttons.h"
#include "cover_view.h"
#include "page.h"

class VisualsScreen : public Screen {
public:
    explicit VisualsScreen(SpinApp *app);

    void open() override;

    void close() override;

    void refresh(double now) override;

    void onKeys(unsigned int pressed, unsigned int held) override;

private:
    void showBar(double seconds);

    bool isOpen() const { return buttons->getFocus() != Control::None; }

    c2d::Rectangle *bar;
    c2d::RectangleShape *fill;
    Buttons *buttons;
    VolumeBar *volume;
    CoverView *cover;
    Label *title, *artist, *time, *visual, *hints, *leave;
    Control last = Control::Play;
    unsigned int songVersion = 0;
    float shown = 0;
    double barUntil = 0;
};

#endif
