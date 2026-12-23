#include "visuals_screen.h"
#include "spin_app.h"

#include <algorithm>
#include <cmath>

using namespace c2d;

static const float INFO_H = 98;
static const float CONTROLS_H = 214;
static const double INFO_SECONDS = 5;
static const double CONTROLS_SECONDS = 10;

namespace {
    class FullPicture : public Rectangle {
    public:
        FullPicture(const Vector2f &size, Milkdrop &milkdrop) : Rectangle(size), milkdrop(milkdrop) {}

    protected:
        void onDraw(Transform &, bool draw) override {
            if (draw) {
                milkdrop.render(timeNow());
            }
        }

    private:
        Milkdrop &milkdrop;
    };
}

VisualsScreen::VisualsScreen(SpinApp *a) : Screen(a) {
    VisualsScreen::add(new FullPicture(VisualsScreen::getSize(), app->getMilkdrop()));

    bar = new Rectangle(Vector2f{ui.width * ui.s, CONTROLS_H * ui.s});
    VisualsScreen::add(bar);
    ui.box(bar, Color(THEME_BG.r, THEME_BG.g, THEME_BG.b, 240), 0, 0, ui.width, CONTROLS_H);
    ui.box(bar, THEME_TILE, 0, 0, ui.width, 4);
    fill = ui.box(bar, THEME_ACCENT, 0, 0, 1, 4);

    const float left = THEME_RAIL_W, right = ui.width - THEME_RAIL_W;
    cover = new CoverView(ui, app->getCovers(), left, 14, THEME_THUMB, false);
    bar->add(cover);
    title = ui.text(bar, Medium, THEME_TEXT, left + THEME_THUMB + 14, 25, 560, Origin::Left);
    artist = ui.text(bar, Small, THEME_DIM, left + THEME_THUMB + 14, 48, 560, Origin::Left);
    time = ui.text(bar, Medium, THEME_TEXT, right, 25, 0, Origin::Right);
    visual = ui.text(bar, Small, THEME_DIM, right, 48, 500, Origin::Right);
    hints = ui.text(bar, Small, THEME_DIM, left, INFO_H - 17, right - left, Origin::Left);
    leave = ui.text(bar, Small, THEME_DIM, right, CONTROLS_H - 17, 0, Origin::Right);
    leave->show("Circle: Close");

    buttons = new Buttons(ui, ui.width, CONTROLS_H);
    bar->add(buttons);
    const float row = 74, step = Buttons::ICON_W + 12;
    buttons->addIcon(0, Control::Shuffle, left, row, "shuffle.png");
    buttons->addIcon(0, Control::Previous, left + step, row, "previous.png");
    buttons->addIcon(0, Control::Play, left + step * 2, row, "btn_pause.png", "btn_play.png");
    buttons->addIcon(0, Control::Next, left + step * 3, row, "next.png");
    buttons->addIcon(0, Control::Favorite, left + step * 4, row, "heart_line.png", "heart.png");
    const float loud = right - Buttons::ICON_W, track = 260;
    buttons->addIcon(0, Control::Quieter, loud - track - 32 - Buttons::ICON_W, row, "minus.png");
    buttons->addIcon(0, Control::Louder, loud, row, "plus.png");
    volume = new VolumeBar(ui, loud - track - 16, row, track);
    bar->add(volume);
    const Control visuals[5] = {Control::LastVisual, Control::NextVisual, Control::LikeVisual, Control::OnlyLiked,
                                Control::KeepVisual};
    const float wide = (right - left - 12 * 4) / 5;
    for (int i = 0; i < 5; i++) {
        buttons->addText(1, visuals[i], left + (wide + 12) * (float) i, row + 56, wide, 40, " ");
    }
}

void VisualsScreen::open() {
    shown = 0;
    showBar(INFO_SECONDS);
}

void VisualsScreen::close() {
    buttons->unfocus();
}

void VisualsScreen::showBar(double seconds) {
    barUntil = timeNow() + seconds;
}

void VisualsScreen::refresh(double now) {
    const Player &player = app->getPlayer();
    const Milkdrop &milkdrop = app->getMilkdrop();
    if (player.getSongVersion() != songVersion) {
        songVersion = player.getSongVersion();
        title->show(player.getTitle());
        artist->show(player.getArtist());
        cover->show(player.playingCover());
        barUntil = std::max(barUntil, now + INFO_SECONDS);
    }
    const bool covered = app->getRail()->isFocused();
    if (isOpen() && (covered || now >= barUntil)) {
        last = buttons->getFocus();
        buttons->unfocus();
    }
    const bool info = player.isPaused() || !milkdrop.isReady() || now < barUntil;
    const float wanted = covered ? 0 : isOpen() ? CONTROLS_H : info ? INFO_H : 0;
    shown = covered ? 0 : shown + (wanted - shown) * 0.25f;
    if (std::fabs(shown - wanted) < 0.5f) {
        shown = wanted;
    }
    bar->setVisibility(shown > 0 ? Visibility::Visible : Visibility::Hidden);
    if (shown <= 0) {
        return;
    }
    bar->setPosition(0, std::round((ui.height - shown) * ui.s));
    buttons->setVisibility(isOpen() ? Visibility::Visible : Visibility::Hidden);
    volume->setVisibility(isOpen() ? Visibility::Visible : Visibility::Hidden);
    leave->setVisibility(isOpen() ? Visibility::Visible : Visibility::Hidden);
    hints->setPosition(THEME_RAIL_W * ui.s, ((isOpen() ? CONTROLS_H : INFO_H) - 17) * ui.s);
    hints->setFillColor(isOpen() ? THEME_TEXT : THEME_DIM);
    if (isOpen()) {
        app->showControls(*buttons, *volume);
        hints->show(app->describe(buttons->getFocus()));
    } else {
        hints->show("Cross: Controls     D-pad: Change the visual     Sticks: Steer it     Circle: Back");
    }
    const double length = player.getDuration();
    const auto part = (float) (length > 0 ? std::min(1.0, player.getPosition() / length) : 0);
    fill->setSize(std::max(1.0f, ui.width * ui.s * part), 4 * ui.s);
    time->show(clockText(player.getPosition()) + " / " + clockText(length));
    visual->show(!milkdrop.isReady() ? "Starting the visuals" : milkdrop.label());
}

void VisualsScreen::onKeys(unsigned int pressed, unsigned int held) {
    Milkdrop &milkdrop = app->getMilkdrop();
    if (isOpen()) {
        showBar(CONTROLS_SECONDS);
        if (pressed & Input::Key::Fire2) {
            last = buttons->getFocus();
            buttons->unfocus();
            barUntil = 0;
        } else if (held & (Input::Key::Up | Input::Key::Down | Input::Key::Left | Input::Key::Right)) {
            buttons->move(held);
        } else {
            app->press(buttons->getFocus(), pressed, held);
        }
    } else if (pressed & Input::Key::Fire1) {
        showBar(CONTROLS_SECONDS);
        buttons->focus(last);
    } else if (pressed & Input::Key::Fire2) {
        app->openList();
    } else if (pressed & (Input::Key::Right | Input::Key::Up)) {
        showBar(INFO_SECONDS);
        milkdrop.next(true);
    } else if (pressed & (Input::Key::Left | Input::Key::Down)) {
        showBar(INFO_SECONDS);
        milkdrop.previous();
    }
}
