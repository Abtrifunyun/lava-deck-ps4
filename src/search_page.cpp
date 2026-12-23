#include "search_page.h"
#include "spin_app.h"

#include <algorithm>

using namespace c2d;

SearchPage::SearchPage(SpinApp *a) : Page(a, "SEARCH", " ", true) {
    const float listWidth = ui.width - THEME_CONTENT_X - THEME_MARGIN - THEME_SIDE_W - THEME_SIDE_GAP;
    list = new ListView(ui, app->getCovers(), listWidth, ui.height - THEME_HEADER_H - THEME_BAR_H - 6);
    list->setPosition(THEME_CONTENT_X * ui.s, THEME_HEADER_H * ui.s);
    SearchPage::add(list);
    message = ui.text(this, Medium, THEME_SOFT, THEME_CONTENT_X, THEME_HEADER_H + 10);
    message->setSizeMax(listWidth * ui.s, 300 * ui.s);
    message->setOverflow(Text::NewLine);
    const float x = ui.width - THEME_MARGIN - THEME_SIDE_W;
    ui.box(this, theme.glass(), x - 14, THEME_HEADER_H - 14, THEME_SIDE_W + 28, Keyboard::height() + 28);
    keyboard = new Keyboard(ui, THEME_SIDE_W, "Clear");
    keyboard->setPosition(x * ui.s, THEME_HEADER_H * ui.s);
    SearchPage::add(keyboard);
}

void SearchPage::open() {
    stale = true;
    focus = Focus::Keys;
}

void SearchPage::search() {
    found = songs.find(query);
    index = 0;
    select(0, false);
}

std::string SearchPage::songPath() const {
    return found.empty() ? "" : app->getPlayer().getSongs()[(size_t) found[(size_t) index]].path;
}

void SearchPage::refresh(double) {
    const Player &player = app->getPlayer();
    if (!stale && player.getListVersion() == listVersion && player.getSongVersion() == songVersion &&
        player.isPaused() == wasPaused) {
        return;
    }
    if (player.getLibraryVersion() != libraryVersion) {
        libraryVersion = player.getLibraryVersion();
        songs.clear();
        for (const Player::Song &song: player.getSongs()) {
            songs.add(song.title, song.artist, song.album);
        }
        found = songs.find(query);
    }
    stale = false;
    listVersion = player.getListVersion();
    songVersion = player.getSongVersion();
    wasPaused = player.isPaused();
    select(index, false);
}

void SearchPage::select(int i, bool animate) {
    const Player &player = app->getPlayer();
    const auto &all = player.getSongs();
    index = std::max(0, std::min(i, (int) found.size() - 1));
    if (found.empty()) {
        focus = Focus::Keys;
    }
    const bool typing = focus == Focus::Keys;
    keyboard->setFocus(typing);
    list->setFocus(focus == Focus::List, focus == Focus::Heart);
    message->setVisibility(found.empty() ? Visibility::Visible : Visibility::Hidden);
    if (found.empty()) {
        message->setString(query.empty() ? "Type a song, an artist or an album." : "No songs found.");
    }
    const std::string count = query.empty() ? "" : std::to_string(found.size()) + (found.size() == 1 ? " song" : " songs");
    if (typing || found.empty()) {
        setHeader("SEARCH", query.empty() ? "Search your music" : query + "_", count);
        setCover({});
    } else {
        const Player::Song &song = all[(size_t) found[(size_t) index]];
        setHeader("SEARCH   " + query + "   " + std::to_string(index + 1) + " / " + std::to_string(found.size()), song.title, song.info);
        setCover(player.songCover(found[(size_t) index]));
    }
    list->show(index, (int) found.size(), animate, [&](int row) {
        const int item = found[(size_t) row];
        const Player::Song &song = all[(size_t) item];
        return ListView::Entry{song.title, song.info, item == player.getCurrent(), ListView::Icon::None,
                               player.songCover(item), player.getFavorites().has(song.path), true};
    });
    app->getRail()->setHints(typing ? "Cross: Type     Square: Delete     Triangle: Space     L2: Songs     Circle: Back"
                             : focus == Focus::Heart
                               ? std::string(player.getFavorites().has(songPath()) ? "Cross: Remove from favorites" : "Cross: Add to favorites") +
                                 "     Left: Back     Right: Keyboard"
                               : "Cross: Play     Triangle: Playlists     Circle: Keyboard     Left: Menu     Right: Favorite, then keyboard");
}

void SearchPage::play() {
    Player &player = app->getPlayer();
    const bool already = found[(size_t) index] == player.getCurrent() && !player.isPaused();
    player.playSongs(found, index);
    if (already) {
        app->openItem(NavRail::Item::Visuals);
    }
}

void SearchPage::onKeys(unsigned int pressed, unsigned int held) {
    const int page = list->pageSize();
    if (focus == Focus::Keys) {
        if (held & (Input::Key::Up | Input::Key::Down | Input::Key::Left | Input::Key::Right)) {
            if (!keyboard->move(held) && (pressed & Input::Key::Left)) {
                if (found.empty()) {
                    app->getRail()->focus();
                } else {
                    focus = Focus::List;
                    select(index, false);
                }
            }
        } else if (pressed & Input::Key::Fire2) {
            app->getRail()->focus();
        } else if (pressed & (Input::Key::Fire5 | Input::Key::Fire6)) {
            focus = Focus::List;
            select(index, false);
        } else {
            bool clear = false;
            if (keyboard->type(pressed, held, query, clear) || clear) {
                query = clear ? "" : query;
                search();
            }
        }
        return;
    }
    if (held & Input::Key::Up) {
        focus = Focus::List;
        select(index - 1, true);
    } else if (held & Input::Key::Down) {
        focus = Focus::List;
        select(index + 1, true);
    } else if (held & Input::Key::Fire5) {
        select(index - page, true);
    } else if (held & Input::Key::Fire6) {
        select(index + page, true);
    } else if (pressed & Input::Key::Fire4) {
        app->getMenu()->chooseFor(songPath());
    } else if (focus == Focus::Heart) {
        if (pressed & Input::Key::Fire1) {
            app->getPlayer().toggleFavorite(songPath());
        } else if (pressed & (Input::Key::Left | Input::Key::Fire2)) {
            focus = Focus::List;
        } else if (pressed & Input::Key::Right) {
            focus = Focus::Keys;
        }
        select(index, false);
    } else if (pressed & Input::Key::Fire1) {
        play();
    } else if (pressed & Input::Key::Right) {
        focus = Focus::Heart;
        select(index, false);
    } else if (pressed & Input::Key::Fire2) {
        focus = Focus::Keys;
        select(index, false);
    } else if (pressed & Input::Key::Left) {
        app->getRail()->focus();
    }
}
