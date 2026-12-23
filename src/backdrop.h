#ifndef SPIN_BACKDROP_H
#define SPIN_BACKDROP_H

#include <vector>
#include "ui.h"

class Backdrop : public c2d::Rectangle {
public:
    explicit Backdrop(const c2d::Vector2f &size);

    static void paint(const Theme &look, const c2d::FloatRect &area, const c2d::Vector2f &screen, float calm,
                      unsigned int framebuffer = 0);

    static void setMusic(float level, float kick);

protected:
    void onDraw(c2d::Transform &transform, bool draw) override;

private:
    void watchSpeed(double now);

    void drawScaled();

    std::vector<float> gaps;
    double lastFrame = 0, born = 0;
    int slowWindows = 0;
};

#endif
