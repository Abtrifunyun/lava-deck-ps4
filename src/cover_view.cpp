#include "cover_view.h"

#include <cstring>

using namespace c2d;

CoverView::CoverView(const Ui &ui, Covers &c, float x, float y, float size, bool big)
        : Rectangle(Vector2f{size * ui.s, size * ui.s}), covers(c), pixels(big ? c.getLargeSize() : c.getSmallSize()),
          large(big) {
    CoverView::setPosition((float) (int) (x * ui.s), (float) (int) (y * ui.s));
    frame = ui.box(this, THEME_ACCENT, -2, -2, size + 4, size + 4);
    frame->setVisibility(Visibility::Hidden);
    ui.box(this, THEME_TILE, 0, 0, size, size);
    icon = ui.picture(this, "album.png", size / 2, size / 2, size * 0.45f);
    icon->setFillColor(THEME_DIM);
    texture = new C2DTexture(Vector2f{(float) pixels, (float) pixels}, Texture::Format::RGBA8);
    const float scale = size * ui.s / (float) pixels;
    texture->setScale(scale, scale);
    texture->setVisibility(Visibility::Hidden);
    CoverView::add(texture);
}

void CoverView::setPlaying(bool playing) {
    frame->setVisibility(playing ? Visibility::Visible : Visibility::Hidden);
}

void CoverView::show(const CoverRequest &next) {
    if (next.key == request.key) {
        return;
    }
    request = next;
    found = false;
    pending = !request.empty();
    texture->setVisibility(Visibility::Hidden);
}

void CoverView::onUpdate() {
    if (epoch != covers.getEpoch()) {
        epoch = covers.getEpoch();
        pending = pending || (!found && !request.empty());
    }
    if (pending && isVisible()) {
        std::shared_ptr<const Cover> cover;
        if (covers.find(request, cover)) {
            pending = false;
            found = cover != nullptr;
            if (found) {
                const std::vector<uint8_t> &from = large ? cover->large : cover->small;
                void *to = nullptr;
                int pitch = 0;
                texture->lock(nullptr, &to, &pitch);
                for (int row = 0; row < pixels; row++) {
                    memcpy((uint8_t *) to + (size_t) row * (size_t) pitch, &from[(size_t) row * (size_t) pixels * 4],
                           (size_t) pixels * 4);
                }
                texture->unlock();
                texture->setVisibility(Visibility::Visible);
            }
        }
    }
    Rectangle::onUpdate();
}
