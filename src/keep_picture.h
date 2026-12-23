#ifndef SPIN_KEEP_PICTURE_H
#define SPIN_KEEP_PICTURE_H

#include "ui.h"

class KeepPicture : public c2d::Rectangle {
public:
    KeepPicture(const Ui &ui, const c2d::Vector2f &size);

    void showSeconds(int seconds);

private:
    Label *countdown;
};

#endif
