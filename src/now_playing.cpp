#include "now_playing.h"
#include "spin_app.h"

#include <algorithm>

using namespace c2d;

NowPlaying::NowPlaying(SpinApp *a, bool views, bool sort)
        : Rectangle(Vector2f{THEME_SIDE_W * a->getUi().s, 540 * a->getUi().s}), app(a), ui(a->getUi()) {
    const float x = ui.width - THEME_MARGIN - THEME_SIDE_W;
    const float pictureHeight = THEME_BIG_COVER;
    NowPlaying::setPosition(x * ui.s, THEME_HEADER_H * ui.s);

    buttons = new Buttons(ui, THEME_SIDE_W, 540);
    NowPlaying::add(buttons);
    if (views) {
        const float width = (THEME_SIDE_W - 16) / 3.0f;
        buttons->addText(0, Control::Artists, 0, -106, width, 36, "Artists");
        buttons->addText(0, Control::Albums, width + 8, -106, width, 36, "Albums");
        buttons->addText(0, Control::Folders, (width + 8) * 2, -106, width, 36, "Folders");
    }
    if (sort) {
        buttons->addText(1, Control::Sort, 0, -60, THEME_SIDE_W, 36, "Sort");
    }
    const float row = pictureHeight + 156, step = (THEME_SIDE_W - Buttons::ICON_W) / 4.0f;
    buttons->addIcon(3, Control::Shuffle, 0, row, "shuffle.png");
    buttons->addIcon(3, Control::Previous, step, row, "previous.png");
    buttons->addIcon(3, Control::Play, step * 2, row, "btn_pause.png", "btn_play.png");
    buttons->addIcon(3, Control::Next, step * 3, row, "next.png");
    buttons->addIcon(3, Control::Favorite, step * 4, row, "heart_line.png", "heart.png");
    buttons->addIcon(4, Control::Quieter, 0, row + 60, "minus.png");
    buttons->addIcon(4, Control::Louder, THEME_SIDE_W - Buttons::ICON_W, row + 60, "plus.png");
    volume = new VolumeBar(ui, Buttons::ICON_W + 16, row + 60, THEME_SIDE_W - (Buttons::ICON_W + 16) * 2);
    NowPlaying::add(volume);
    ui.box(this, THEME_PANEL, 0, 0, THEME_SIDE_W, pictureHeight);
    cover = new CoverView(ui, app->getCovers(), (THEME_SIDE_W - THEME_BIG_COVER) / 2, 0, THEME_BIG_COVER, true);
    NowPlaying::add(cover);

    const float y = pictureHeight + 16;
    const float x2 = 0;
    title = ui.text(this, Medium, THEME_TEXT, x2, y + 8, THEME_SIDE_W - x2);
    artist = ui.text(this, Small, THEME_SOFT, x2, y + 38, THEME_SIDE_W - x2);
    time = ui.text(this, Small, THEME_DIM, x2, y + 64, THEME_SIDE_W - x2);
    ui.box(this, THEME_TILE, 0, y + 112, THEME_SIDE_W, 4);
    fill = ui.box(this, THEME_ACCENT, 0, y + 112, 1, 4);
    caption = ui.text(this, Small, THEME_DIM, 0, row + 118, THEME_SIDE_W);
}

void NowPlaying::refresh() {
    const Player &player = app->getPlayer();
    title->show(player.getTitle());
    artist->show(player.getArtist());
    cover->show(player.playingCover());
    const double length = player.getDuration();
    const auto part = (float) (length > 0 ? std::min(1.0, player.getPosition() / length) : 0);
    fill->setSize(std::max(1.0f, THEME_SIDE_W * ui.s * part), 4 * ui.s);
    time->show(clockText(player.getPosition()) + " / " + clockText(length) + (player.isPaused() ? "   |   Paused" : ""));
    app->showControls(*buttons, *volume);
    caption->setFillColor(isFocused() ? THEME_TEXT : THEME_DIM);
    caption->show(isFocused() ? app->describe(buttons->getFocus()) : "");
}

void NowPlaying::showView(int view) {
    buttons->setOn(Control::Artists, view == 0);
    buttons->setOn(Control::Albums, view == 1);
    buttons->setOn(Control::Folders, view == 2);
}

void NowPlaying::showSort(const std::string &text) {
    buttons->setText(Control::Sort, text);
}

void NowPlaying::focusTop() {
    buttons->focus(buttons->first());
}

void NowPlaying::unfocus() {
    if (isFocused()) {
        last = buttons->getFocus() < Control::FullScreen ? Control::Play : buttons->getFocus();
        buttons->unfocus();
    }
}

Control NowPlaying::onKeys(unsigned int pressed, unsigned int held) {
    const Control at = buttons->getFocus();
    if (held & (Input::Key::Up | Input::Key::Down | Input::Key::Left | Input::Key::Right)) {
        return !buttons->move(held) && (pressed & Input::Key::Left) ? Control::Leave : Control::None;
    }
    if (pressed & Input::Key::Fire2) {
        return Control::Leave;
    }
    return app->press(at, pressed, held) ? Control::None : pressed & Input::Key::Fire1 ? at : Control::None;
}
