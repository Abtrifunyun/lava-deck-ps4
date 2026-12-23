#include "keep_picture.h"

using namespace c2d;

static const float PANEL_W = 620;
static const float PANEL_H = 210;

KeepPicture::KeepPicture(const Ui &ui, const Vector2f &size) : Rectangle(size) {
    ui.box(this, Color(0, 0, 0, 170), 0, 0, ui.width, ui.height);
    const float x = (ui.width - PANEL_W) / 2, y = (ui.height - PANEL_H) / 2;
    ui.box(this, THEME_PANEL, x, y, PANEL_W, PANEL_H);
    ui.box(this, THEME_ACCENT, x, y, PANEL_W, 4);
    ui.text(this, Big, THEME_TEXT, x + 28, y + 26)->show("Picture size: 4K");
    ui.text(this, Medium, THEME_SOFT, x + 28, y + 76, PANEL_W - 56)->show("If this looks right, press Cross to keep it.");
    countdown = ui.text(this, Medium, THEME_ACCENT, x + 28, y + 112, PANEL_W - 56);
    ui.text(this, Small, THEME_DIM, x + 28, y + 164, PANEL_W - 56)
            ->show("With no answer, Lava Deck closes and starts in 1080p next time.");
    KeepPicture::setVisibility(Visibility::Hidden);
}

void KeepPicture::showSeconds(int seconds) {
    countdown->show("Going back to 1080p in " + std::to_string(seconds) + (seconds == 1 ? " second" : " seconds"));
}
