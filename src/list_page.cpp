#include "list_page.h"
#include "spin_app.h"

using namespace c2d;

ListPage::ListPage(SpinApp *a, const std::string &location, bool views, bool sort) : Page(a, location, " ", true) {
    const float listWidth = ui.width - THEME_CONTENT_X - THEME_MARGIN - THEME_SIDE_W - THEME_SIDE_GAP;
    list = new ListView(ui, app->getCovers(), listWidth, ui.height - THEME_HEADER_H - THEME_BAR_H - 6);
    list->setPosition(THEME_CONTENT_X * ui.s, THEME_HEADER_H * ui.s);
    ListPage::add(list);

    message = ui.text(this, Medium, THEME_SOFT, THEME_CONTENT_X, THEME_HEADER_H + 10);
    message->setSizeMax(listWidth * ui.s, 300 * ui.s);
    message->setOverflow(Text::NewLine);

    playing = new NowPlaying(app, views, sort);
    ListPage::add(playing);
}

void ListPage::close() {
    onHeart = false;
    playing->unfocus();
}

void ListPage::showMessage(const std::string &text) {
    message->setVisibility(text.empty() ? Visibility::Hidden : Visibility::Visible);
    if (!text.empty()) {
        message->setString(text);
    }
}

void ListPage::showHints(const std::string &cross) {
    onHeart = onHeart && !songPath().empty();
    list->setFocus(!playing->isFocused() && !onHeart, onHeart);
    const std::string enter = cross.empty() ? "" : "Cross: " + cross + "     ";
    app->getRail()->setHints(playing->isFocused() ? "Cross: Press     Circle: Back to the list"
                             : onHeart ? std::string(app->getPlayer().getFavorites().has(songPath())
                                                     ? "Cross: Remove from favorites" : "Cross: Add to favorites") +
                                         "     Left: Back     Right: Controls"
                                       : enter + (songPath().empty() ? "" : "Triangle: Playlists     ") +
                                         "Circle: Back     Left: Menu     Right: " +
                                         (songPath().empty() ? "Controls" : "Favorite, then controls"));
}

bool ListPage::handleSides(unsigned int pressed, unsigned int held) {
    if (playing->isFocused()) {
        const Control control = playing->onKeys(pressed, held);
        if (control == Control::Leave) {
            playing->unfocus();
            redraw();
        } else if (control != Control::None) {
            onControl(control);
        }
        return true;
    }
    if (onHeart && !(held & (Input::Key::Up | Input::Key::Down | Input::Key::Fire5 | Input::Key::Fire6))) {
        if (pressed & Input::Key::Fire1) {
            app->getPlayer().toggleFavorite(songPath());
        } else if (pressed & (Input::Key::Left | Input::Key::Fire2)) {
            onHeart = false;
        } else if (pressed & Input::Key::Right) {
            onHeart = false;
            playing->focus();
        }
        redraw();
        return true;
    }
    if (pressed & Input::Key::Right) {
        onHeart = !songPath().empty();
        if (!onHeart) {
            playing->focus();
        }
        redraw();
        return true;
    }
    if ((pressed & Input::Key::Up) && isAtTop() && !onHeart) {
        playing->focusTop();
        redraw();
        return true;
    }
    if ((pressed & Input::Key::Fire4) && !songPath().empty()) {
        app->getMenu()->chooseFor(songPath());
        return true;
    }
    if (pressed & Input::Key::Left) {
        app->getRail()->focus();
        return true;
    }
    return false;
}
