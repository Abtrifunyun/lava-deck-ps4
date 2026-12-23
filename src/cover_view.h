#ifndef SPIN_COVER_VIEW_H
#define SPIN_COVER_VIEW_H

#include "covers.h"
#include "ui.h"

class CoverView : public c2d::Rectangle {
public:
    CoverView(const Ui &ui, Covers &covers, float x, float y, float size, bool large);

    void show(const CoverRequest &request);

    bool hasPicture() const { return found; }

    void setPlaying(bool playing);

protected:
    void onUpdate() override;

private:
    Covers &covers;
    CoverRequest request;
    c2d::RectangleShape *frame;
    c2d::Texture *texture, *icon;
    unsigned int epoch = 0;
    const int pixels;
    const bool large;
    bool pending = false, found = false;
};

#endif
