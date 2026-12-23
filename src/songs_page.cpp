#include "songs_page.h"
#include "spin_app.h"

#include <algorithm>

using namespace c2d;

SongsPage::SongsPage(SpinApp *a, bool onlyFavorites)
        : ListPage(a, onlyFavorites ? "FAVORITES" : "SONGS", false, true), favorites(onlyFavorites),
          kind(onlyFavorites ? ListKind::FavoriteSongs : ListKind::AllSongs) {
    sortPanel = new SortPanel(ui);
    SongsPage::add(sortPanel);
}

void SongsPage::open() {
    stale = true;
    sortPanel->close();
    build();
    findPlaying();
}

void SongsPage::build() {
    const auto &songs = app->getPlayer().getSongs();
    const FavoriteSongs &liked = app->getPlayer().getFavorites();
    const SortChoice choice = app->getView().sort(kind);
    order.clear();
    for (size_t i = 0; i < songs.size(); i++) {
        if (!favorites || liked.has(songs[i].path)) {
            order.push_back((int) i);
        }
    }
    sortItems(order, choice, [&](int x, int y) {
        const Player::Song &p = songs[(size_t) x], &q = songs[(size_t) y];
        switch (choice.field) {
            case SortField::Title:
                return TrackFinder::naturalLess(p.title, q.title);
            case SortField::Artist:
                return TrackFinder::naturalLess(p.artist, q.artist);
            case SortField::Album:
                return TrackFinder::naturalLess(p.album, q.album);
            case SortField::Liked:
                return liked.orderOf(p.path) > liked.orderOf(q.path);
            default:
                return p.added > q.added;
        }
    });
}

void SongsPage::findPlaying() {
    const int current = app->getPlayer().getCurrent();
    for (size_t i = 0; i < order.size(); i++) {
        if (order[i] == current) {
            index = (int) i;
        }
    }
}

void SongsPage::refresh(double) {
    const Player &player = app->getPlayer();
    if (stale || player.getListVersion() != listVersion || player.getSongVersion() != songVersion ||
        player.isPaused() != wasPaused || player.isFinding() != wasFinding) {
        if (player.getLibraryVersion() != libraryVersion) {
            libraryVersion = player.getLibraryVersion();
            build();
        }
        stale = false;
        wasFinding = player.isFinding();
        listVersion = player.getListVersion();
        songVersion = player.getSongVersion();
        wasPaused = player.isPaused();
        select(index, false);
    }
    playing->refresh();
}

std::string SongsPage::songPath() const {
    return order.empty() ? "" : app->getPlayer().getSongs()[(size_t) order[(size_t) index]].path;
}

bool SongsPage::canLookAgain() const {
    const Player &player = app->getPlayer();
    return player.getSongs().empty() || player.getFavorites().count() > 0;
}

void SongsPage::showEmpty() {
    const Player &player = app->getPlayer();
    index = 0;
    list->show(0, 0, false, nullptr);
    setCover({});
    if (player.isFinding()) {
        setHeader("LAVA DECK", "Looking for music", "");
        showMessage("Checking USB drives and /data/Music.");
    } else if (player.getSongs().empty()) {
        setHeader("LAVA DECK", "Nothing here yet", "The built-in test song is playing");
        showMessage("No music found.\n\nPlug in a USB drive with songs on it, or copy songs to /data/Music on "
                    "the PS4, then press Cross to look again. Files in the menu browses folders.");
    } else if (player.getFavorites().count() > 0) {
        setHeader("FAVORITES", "Not found right now", "");
        showMessage("None of your favorite songs are in the library.\n\n"
                    "If they are on a USB drive, plug it in, then press Cross to look again.");
    } else {
        setHeader("FAVORITES", "No favorites yet", "");
        showMessage("In any list, highlight a song and press Right to reach its heart.\n\n"
                    "Press Cross there to add the song here, or to take it back out.\n\n"
                    "The heart next to the play button does the same for the song that is playing.");
    }
    showHints(canLookAgain() ? "Look again" : "");
}

void SongsPage::select(int i, bool animate) {
    const Player &player = app->getPlayer();
    const auto &songs = player.getSongs();
    playing->showSort(sortText(kind, app->getView().sort(kind)));
    if (order.empty()) {
        showEmpty();
        return;
    }
    showMessage("");
    index = std::max(0, std::min(i, (int) order.size() - 1));
    const Player::Song &song = songs[(size_t) order[(size_t) index]];
    const FavoriteSongs &liked = player.getFavorites();
    setHeader((favorites ? "FAVORITES   " : "SONGS   ") + std::to_string(index + 1) + " / " + std::to_string(order.size()),
              song.title, favorites && !liked.has(song.path) ? "Removed. Press Cross on the heart to put it back." : song.info);
    setCover(player.songCover(order[(size_t) index]));
    showHints("Play");
    list->show(index, (int) order.size(), animate, [&](int at) {
        const int item = order[(size_t) at];
        return ListView::Entry{songs[(size_t) item].title, songs[(size_t) item].info, item == player.getCurrent(),
                               ListView::Icon::None, player.songCover(item), liked.has(songs[(size_t) item].path), true};
    });
    if (sortPanel->isOpen()) {
        app->getRail()->setHints(SortPanel::hints());
    }
}

void SongsPage::onControl(Control control) {
    if (control == Control::Sort && !order.empty()) {
        sortPanel->open(kind, app->getView().sort(kind));
        select(index, false);
    }
}

void SongsPage::activate() {
    Player &player = app->getPlayer();
    const SortChoice &choice = app->getView().sort(kind);
    if (order.empty()) {
        if (canLookAgain()) {
            player.findMusic();
        }
        return;
    }
    const bool already = order[(size_t) index] == player.getCurrent() && !player.isPaused();
    if (choice.field == SortField::Track && !choice.reversed) {
        player.playSong(order[(size_t) index]);
    } else {
        player.playSongs(order, index);
    }
    if (already) {
        app->openItem(NavRail::Item::Visuals);
    }
}

void SongsPage::onKeys(unsigned int pressed, unsigned int held) {
    const int page = list->pageSize();
    if (sortPanel->isOpen()) {
        if (sortPanel->onKeys(pressed, held, app->getView().sort(kind))) {
            const int kept = order.empty() ? -1 : order[(size_t) index];
            app->getView().save();
            build();
            for (size_t i = 0; i < order.size(); i++) {
                if (order[i] == kept) {
                    index = (int) i;
                }
            }
        }
        select(index, false);
    } else if (handleSides(pressed, held)) {
        return;
    } else if (held & Input::Key::Up) {
        select(index - 1, true);
    } else if (held & Input::Key::Down) {
        select(index + 1, true);
    } else if (held & Input::Key::Fire5) {
        select(index - page, true);
    } else if (held & Input::Key::Fire6) {
        select(index + page, true);
    } else if (pressed & Input::Key::Fire1) {
        activate();
    } else if (pressed & Input::Key::Fire2) {
        app->getRail()->focus();
    }
}
