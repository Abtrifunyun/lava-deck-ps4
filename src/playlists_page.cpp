#include "playlists_page.h"
#include "spin_app.h"

#include <algorithm>

using namespace c2d;

static std::string songCount(int count) {
    return std::to_string(count) + (count == 1 ? " song" : " songs");
}

PlaylistsPage::PlaylistsPage(SpinApp *a) : ListPage(a, "PLAYLISTS", false, false) {}

void PlaylistsPage::open() {
    stale = true;
}

int PlaylistsPage::findSong(const std::string &key) const {
    const Player &player = app->getPlayer();
    const std::string usb = "/mnt/usb/";
    if (key.compare(0, usb.size(), usb) != 0) {
        return player.findSong(key);
    }
    for (int slot = 0; slot < 8; slot++) {
        const int found = player.findSong("/mnt/usb" + std::to_string(slot) + key.substr(usb.size() - 1));
        if (found >= 0) {
            return found;
        }
    }
    return -1;
}

void PlaylistsPage::build() {
    firsts.clear();
    counts.clear();
    order.clear();
    missing = 0;
    bool there = false;
    for (const Playlists::List &list: app->getPlaylists().all()) {
        int first = -1, count = 0;
        for (const std::string &song: list.songs) {
            const int at = findSong(song);
            first = first < 0 ? at : first;
            count += at >= 0;
            if (list.file == opened) {
                missing += at < 0;
                if (at >= 0) {
                    order.push_back(at);
                }
            }
        }
        there = there || list.file == opened;
        firsts.push_back(first);
        counts.push_back(count);
    }
    if (!there) {
        opened.clear();
    }
}

void PlaylistsPage::refresh(double) {
    const Player &player = app->getPlayer();
    if (stale || player.getListVersion() != listVersion || player.getSongVersion() != songVersion ||
        player.isPaused() != wasPaused || app->getPlaylists().getVersion() != playlistsVersion) {
        stale = false;
        listVersion = player.getListVersion();
        songVersion = player.getSongVersion();
        playlistsVersion = app->getPlaylists().getVersion();
        wasPaused = player.isPaused();
        build();
        select(index, false);
    }
    playing->refresh();
}

std::string PlaylistsPage::songPath() const {
    return opened.empty() || order.empty() ? "" : app->getPlayer().getSongs()[(size_t) order[(size_t) index]].path;
}

void PlaylistsPage::select(int i, bool animate) {
    const Player &player = app->getPlayer();
    const auto &lists = app->getPlaylists().all();
    const auto &songs = player.getSongs();
    const bool inside = !opened.empty();
    const int count = inside ? (int) order.size() : (int) lists.size() + 1;
    index = std::max(0, std::min(i, count - 1));
    showMessage("");
    if (!inside) {
        const Playlists::List *chosen = index > 0 ? &lists[(size_t) index - 1] : nullptr;
        const int first = index > 0 ? firsts[(size_t) index - 1] : -1;
        setHeader("PLAYLISTS", chosen ? chosen->name : "New playlist", chosen ? songCount(counts[(size_t) index - 1]) : "");
        setCover(first >= 0 ? player.songCover(first) : CoverRequest{});
        showHints(chosen ? "Open" : "Make one");
        if (chosen && !playing->isFocused()) {
            app->getRail()->setHints("Cross: Open     Triangle: Rename or delete     Circle: Back     Left: Menu     Right: Controls");
        }
        if (lists.empty()) {
            showMessage("\n\n\nPress Triangle on any song to put it in a playlist.");
        }
        list->show(index, count, animate, [&](int row) {
            if (row == 0) {
                return ListView::Entry{"New playlist", "", false, ListView::Icon::None, {}};
            }
            const size_t at = (size_t) row - 1;
            return ListView::Entry{lists[at].name, songCount(counts[at]), false, ListView::Icon::Album,
                                   firsts[at] >= 0 ? player.songCover(firsts[at]) : CoverRequest{}};
        });
        return;
    }
    std::string name;
    for (const Playlists::List &each: lists) {
        name = each.file == opened ? each.name : name;
    }
    const std::string lost = missing == 0 ? "" : songCount(missing) + " not found right now";
    if (order.empty()) {
        setHeader("PLAYLISTS", name, lost);
        setCover({});
        showMessage(missing == 0 ? "Empty. Press Triangle on any song to put it here."
                                 : "None of its songs are in the library. If they are on a USB drive, plug it in.");
        showHints("");
        list->show(0, 0, false, nullptr);
        return;
    }
    const Player::Song &song = songs[(size_t) order[(size_t) index]];
    setHeader("PLAYLISTS   " + name + "   " + std::to_string(index + 1) + " / " + std::to_string(order.size()), song.title,
              song.info + (lost.empty() ? "" : "   |   " + lost));
    setCover(player.songCover(order[(size_t) index]));
    showHints("Play");
    list->show(index, count, animate, [&](int row) {
        const int item = order[(size_t) row];
        return ListView::Entry{songs[(size_t) item].title, songs[(size_t) item].info, item == player.getCurrent(),
                               ListView::Icon::None, player.songCover(item), player.getFavorites().has(songs[(size_t) item].path), true};
    });
}

void PlaylistsPage::activate() {
    const auto &lists = app->getPlaylists().all();
    if (opened.empty()) {
        if (index == 0) {
            app->getMenu()->newList();
        } else {
            opened = lists[(size_t) index - 1].file;
            index = 0;
            build();
            select(0, false);
        }
        return;
    }
    if (order.empty()) {
        return;
    }
    Player &player = app->getPlayer();
    const bool already = order[(size_t) index] == player.getCurrent() && !player.isPaused();
    player.playSongs(order, index);
    if (already) {
        app->openItem(NavRail::Item::Visuals);
    }
}

void PlaylistsPage::leave() {
    if (opened.empty()) {
        app->getRail()->focus();
        return;
    }
    const auto &lists = app->getPlaylists().all();
    for (size_t i = 0; i < lists.size(); i++) {
        if (lists[i].file == opened) {
            index = (int) i + 1;
        }
    }
    opened.clear();
    build();
    select(index, false);
}

void PlaylistsPage::onKeys(unsigned int pressed, unsigned int held) {
    const int page = list->pageSize();
    if (handleSides(pressed, held)) {
        return;
    }
    if (held & Input::Key::Up) {
        select(index - 1, true);
    } else if (held & Input::Key::Down) {
        select(index + 1, true);
    } else if (held & Input::Key::Fire5) {
        select(index - page, true);
    } else if (held & Input::Key::Fire6) {
        select(index + page, true);
    } else if (pressed & Input::Key::Fire1) {
        activate();
    } else if (pressed & Input::Key::Fire4) {
        if (opened.empty() && index > 0) {
            app->getMenu()->optionsFor(index - 1);
        }
    } else if (pressed & Input::Key::Fire2) {
        leave();
    }
}
