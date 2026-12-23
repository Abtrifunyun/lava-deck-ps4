#include "page.h"
#include "spin_app.h"

#include <algorithm>

using namespace c2d;

Screen::Screen(SpinApp *a) : Rectangle(a->getSize()), app(a), ui(a->getUi()) {
    Screen::setVisibility(Visibility::Hidden);
}

Page::Page(SpinApp *a, const std::string &locationText, const std::string &titleText, bool narrow)
        : Screen(a), right(ui.width - THEME_MARGIN - (narrow ? THEME_SIDE_W + THEME_SIDE_GAP : 0)) {
    const float width = right - THEME_CONTENT_X;
    location = ui.text(this, Medium, THEME_ACCENT, THEME_CONTENT_X, 14, width);
    title = ui.text(this, Big, THEME_TEXT, THEME_CONTENT_X, 46, width);
    info = ui.text(this, Small, THEME_ACCENT, THEME_CONTENT_X, 82, width);
    cover = new CoverView(ui, app->getCovers(), THEME_CONTENT_X, 14, THEME_COVER, true);
    cover->setVisibility(Visibility::Hidden);
    Page::add(cover);
    setHeader(locationText, titleText, "");
}

void Page::setHeader(const std::string &locationText, const std::string &titleText, const std::string &infoText) {
    location->show(locationText);
    title->show(titleText);
    info->show(infoText);
}

void Page::setCover(const CoverRequest &request) {
    const bool used = !request.empty();
    const float x = THEME_CONTENT_X + (used ? THEME_COVER + 18 : 0);
    const float width = right - x;
    cover->setVisibility(used ? Visibility::Visible : Visibility::Hidden);
    cover->show(request);
    for (Label *label: {location, title, info}) {
        label->setPosition(x * ui.s, label->getPosition().y);
        label->setLimit(width * ui.s);
    }
}

Highlight::Highlight(const Ui &ui, float width, float height) : Rectangle(Vector2f{width * ui.s, height * ui.s}) {
    auto *gradient = new GradientRectangle(FloatRect{0, 0, width * ui.s, height * ui.s});
    gradient->setColor(theme.ink(34), Color::Transparent, GradientRectangle::Direction::Right);
    Highlight::add(gradient);
    strip = ui.box(this, THEME_ACCENT, 0, 0, 4, height);
    tween = new TweenPosition({0, 0}, {0, 0}, 0.08f);
    tween->setState(TweenState::Stopped);
    Highlight::add(tween);
}

void Highlight::setActive(bool active) {
    strip->setFillColor(active ? THEME_ACCENT : THEME_TILE);
}

void Highlight::moveTo(float y, bool animate) {
    if (animate) {
        tween->setFromTo(getPosition(), {getPosition().x, y}, 0.08f);
        tween->play(TweenDirection::Forward, true);
    } else {
        tween->setState(TweenState::Stopped);
        setPosition(getPosition().x, y);
    }
}

ScrollBar::ScrollBar(const Ui &ui, float width, float height) : Rectangle(Vector2f{width * ui.s, height * ui.s}) {
    ui.box(this, theme.ink(22), 0, 0, width, height);
    thumb = ui.box(this, THEME_ACCENT, 0, 0, width, height);
    ScrollBar::setVisibility(Visibility::Hidden);
}

void ScrollBar::setRange(int index, int count, int visible) {
    if (count <= visible || count <= 1) {
        setVisibility(Visibility::Hidden);
        return;
    }
    setVisibility(Visibility::Visible);
    const float length = getSize().y;
    const float thumbLength = std::max(length * 0.06f, length * (float) visible / (float) count);
    thumb->setSize(getSize().x, thumbLength);
    thumb->setPosition(0, (length - thumbLength) * (float) index / (float) (count - 1));
}
