#include "library_page.h"
#include "spin_app.h"

#include <algorithm>

using namespace c2d;

static const char *VIEW_NAMES[3] = {"Artists", "Albums", "Folders"};

static std::string plural(int number, const char *word) {
    return std::to_string(number) + " " + word + (number == 1 ? "" : "s");
}

static std::string minutes(double seconds) {
    const int total = (int) (seconds / 60 + 0.5);
    return total >= 60 ? std::to_string(total / 60) + " h " + std::to_string(total % 60) + " min"
                       : std::to_string(total) + " min";
}

static std::string describe(const Player::Album &album) {
    return (album.year > 0 ? std::to_string(album.year) + "   |   " : "") + plural((int) album.songs.size(), "song") +
           (album.seconds > 0 ? "   |   " + minutes(album.seconds) : "");
}

static std::string parentName(const std::string &path) {
    const auto slash = path.rfind('/');
    const std::string parent = slash == std::string::npos ? "" : path.substr(0, slash);
    const auto before = parent.rfind('/');
    return before == std::string::npos ? parent : parent.substr(before + 1);
}

LibraryPage::LibraryPage(SpinApp *a) : ListPage(a, "LIBRARY", true, true) {
    sortPanel = new SortPanel(ui);
    LibraryPage::add(sortPanel);
}

std::string LibraryPage::songPath() const {
    return items[level].empty() || !onSongs() ? "" : app->getPlayer().getSongs()[(size_t) items[level][(size_t) at[level]]].path;
}

void LibraryPage::open() {
    stale = true;
    sortPanel->close();
}

ListKind LibraryPage::kindAt(int which) const {
    const int view = app->getView().view;
    if (view == 0) {
        return which == 0 ? ListKind::Artists : which == 1 ? ListKind::ArtistAlbums : ListKind::AlbumSongs;
    }
    if (view == 1) {
        return which == 0 ? ListKind::AllAlbums : ListKind::AlbumSongs;
    }
    return which == 0 ? ListKind::Folders : ListKind::FolderSongs;
}

bool LibraryPage::onSongs() const {
    return kind() == ListKind::AlbumSongs || kind() == ListKind::FolderSongs;
}

void LibraryPage::build(int which) {
    const Player &player = app->getPlayer();
    const auto &artists = player.getArtists();
    const auto &albums = player.getAlbums();
    const auto &folders = player.getFolders();
    const auto &songs = player.getSongs();
    const ListKind listKind = kindAt(which);
    const SortChoice choice = app->getView().sort(listKind);
    std::vector<int> &out = items[which];
    out.clear();
    if (artists.empty()) {
        return;
    }
    const auto byName = [](const std::string &x, const std::string &y) { return TrackFinder::naturalLess(x, y); };
    const auto fill = [&](size_t count) {
        for (size_t i = 0; i < count; i++) {
            out.push_back((int) i);
        }
    };
    if (listKind == ListKind::Artists) {
        fill(artists.size());
        sortItems(out, choice, [&](int x, int y) {
            const Player::Artist &p = artists[(size_t) x], &q = artists[(size_t) y];
            return choice.field == SortField::Added ? p.added > q.added : byName(p.name, q.name);
        });
    } else if (listKind == ListKind::ArtistAlbums || listKind == ListKind::AllAlbums) {
        const bool all = listKind == ListKind::AllAlbums;
        artist = std::min(artist, (int) artists.size() - 1);
        fill(all ? albums.size() : artists[(size_t) artist].albums.size());
        const auto get = [&](int index) -> const Player::Album & {
            return all ? albums[(size_t) index] : artists[(size_t) artist].albums[(size_t) index];
        };
        sortItems(out, choice, [&](int x, int y) {
            const Player::Album &p = get(x), &q = get(y);
            switch (choice.field) {
                case SortField::Year:
                    return p.year < q.year;
                case SortField::Added:
                    return p.added > q.added;
                case SortField::Name:
                    return byName(p.name, q.name);
                default:
                    return x < y;
            }
        });
    } else if (listKind == ListKind::Folders) {
        fill(folders.size());
        sortItems(out, choice, [&](int x, int y) {
            const Player::Folder &p = folders[(size_t) x], &q = folders[(size_t) y];
            return choice.field == SortField::Added ? p.added > q.added : byName(p.name, q.name);
        });
    } else {
        if (listKind == ListKind::FolderSongs) {
            folder = std::min(folder, (int) folders.size() - 1);
            out = folders[(size_t) folder].songs;
        } else {
            out = openAlbum().songs;
        }
        sortItems(out, choice, [&](int x, int y) {
            const Player::Song &p = songs[(size_t) x], &q = songs[(size_t) y];
            switch (choice.field) {
                case SortField::Title:
                    return byName(p.title, q.title);
                case SortField::Artist:
                    return byName(p.artist, q.artist);
                case SortField::Album:
                    return byName(p.album, q.album);
                default:
                    return p.added > q.added;
            }
        });
    }
}

void LibraryPage::refresh(double) {
    const Player &player = app->getPlayer();
    const int done = player.isReadingDetails() ? player.detailsDone() / 25 : -1;
    if (stale || player.getListVersion() != listVersion || player.getSongVersion() != songVersion ||
        player.isPaused() != wasPaused || player.isFinding() != wasFinding || done != shownDone) {
        if (stale || player.getLibraryVersion() != libraryVersion) {
            if (player.getLibraryVersion() != libraryVersion) {
                level = 0;
                at[1] = at[2] = 0;
                sortPanel->close();
            }
            for (int which = 0; which <= level; which++) {
                build(which);
            }
        }
        stale = false;
        shownDone = done;
        wasFinding = player.isFinding();
        listVersion = player.getListVersion();
        libraryVersion = player.getLibraryVersion();
        songVersion = player.getSongVersion();
        wasPaused = player.isPaused();
        select(at[level], false);
    }
    playing->refresh();
}

const Player::Album &LibraryPage::openAlbum() const {
    const Player &player = app->getPlayer();
    if (app->getView().view == 1) {
        const auto &albums = player.getAlbums();
        return albums[(size_t) std::min(anyAlbum, (int) albums.size() - 1)];
    }
    const auto &artists = player.getArtists();
    const Player::Artist &owner = artists[(size_t) std::min(artist, (int) artists.size() - 1)];
    return owner.albums[(size_t) std::min(artistAlbum, (int) owner.albums.size() - 1)];
}

void LibraryPage::showEmpty() {
    const Player &player = app->getPlayer();
    const auto &songs = player.getSongs();
    list->show(0, 0, false, nullptr);
    setCover({});
    if (player.isFinding()) {
        setHeader("LIBRARY", "Looking for music", "");
        showMessage("Checking USB drives and /data/Music.");
    } else if (!songs.empty()) {
        setHeader("LIBRARY", "Reading song details", "This only takes long the first time");
        showMessage(std::to_string(player.detailsDone()) + " of " + std::to_string(songs.size()) +
                    " songs read.\n\nThe music already plays: Songs and Files in the menu work now.");
    } else {
        setHeader("LIBRARY", "Nothing here yet", "The built-in test song is playing");
        showMessage("No music found.\n\nPlug in a USB drive with songs on it, or copy songs to /data/Music on "
                    "the PS4, then press Cross to look again.");
    }
    showHints(songs.empty() && !player.isFinding() ? "Look again" : "");
}

void LibraryPage::select(int i, bool animate) {
    const Player &player = app->getPlayer();
    const auto &artists = player.getArtists();
    const auto &albums = player.getAlbums();
    const auto &folders = player.getFolders();
    const auto &songs = player.getSongs();
    const std::vector<int> &shown = items[level];
    playing->showView(app->getView().view);
    playing->showSort(sortText(kind(), app->getView().sort(kind())));
    if (shown.empty()) {
        showEmpty();
        return;
    }
    showMessage("");

    const int view = app->getView().view;
    const ListKind listKind = kind();
    at[level] = std::max(0, std::min(i, (int) shown.size() - 1));
    const int current = player.getCurrent();
    const Player::Song *now = current >= 0 ? &songs[(size_t) current] : nullptr;
    const std::string position = "   |   " + std::to_string(at[level] + 1) + " / " + std::to_string(shown.size());
    const bool discs = listKind == ListKind::AlbumSongs &&
                       songs[(size_t) shown.front()].disc != songs[(size_t) shown.back()].disc;

    const auto entry = [&](int row) {
        const int item = shown[(size_t) row];
        ListView::Entry out;
        if (listKind == ListKind::Artists) {
            const Player::Artist &each = artists[(size_t) item];
            out = {each.name, plural((int) each.albums.size(), "album") + "   |   " + plural(each.songs, "song"),
                   now && now->artistAt == item, ListView::Icon::Artist, {}};
        } else if (listKind == ListKind::ArtistAlbums) {
            const Player::Album &each = artists[(size_t) artist].albums[(size_t) item];
            out = {each.name, describe(each), now && now->artistAt == artist && now->albumAt == item,
                   ListView::Icon::Album, player.songCover(each.songs.front())};
        } else if (listKind == ListKind::AllAlbums) {
            const Player::Album &each = albums[(size_t) item];
            out = {each.name, each.artist + "   |   " + describe(each), now && now->anyAlbumAt == item,
                   ListView::Icon::Album, player.albumCover(item)};
        } else if (listKind == ListKind::Folders) {
            const Player::Folder &each = folders[(size_t) item];
            out = {each.name, plural((int) each.songs.size(), "song") + "   |   in " + parentName(each.path),
                   now && now->folderAt == item, ListView::Icon::Folder, player.folderCover(item)};
        } else {
            const Player::Song &song = songs[(size_t) item];
            std::string detail;
            if (listKind == ListKind::FolderSongs) {
                detail = song.info;
            } else {
                detail = discs && song.disc > 0 ? "Disc " + std::to_string(song.disc) + ", " : "";
                detail += song.track > 0 ? (detail.empty() ? "Track " : "track ") + std::to_string(song.track) : "";
            }
            if (song.seconds > 0) {
                detail += (detail.empty() ? "" : "   |   ") + clockText(song.seconds);
            }
            if (detail.empty()) {
                detail = song.info;
            }
            out = {song.title, detail, item == current, ListView::Icon::None,
                   listKind == ListKind::FolderSongs ? player.songCover(item) : CoverRequest{},
                   player.getFavorites().has(song.path), true};
        }
        return out;
    };

    std::string location = std::string("LIBRARY   ") + VIEW_NAMES[view];
    if (level > 0) {
        if (view == 0) {
            location = "LIBRARY   " + artists[(size_t) artist].name;
            if (level == 2) {
                location += "  /  " + openAlbum().name;
            }
        } else if (view == 1) {
            location += "  /  " + openAlbum().name;
        } else {
            location += "  /  " + folders[(size_t) folder].name;
        }
    }
    const ListView::Entry chosen = entry(at[level]);
    setHeader(location, chosen.title, chosen.info + position);
    setCover(listKind == ListKind::AlbumSongs ? player.songCover(shown[(size_t) at[level]]) : chosen.cover);
    showHints(onSongs() ? "Play" : "Open");
    list->show(at[level], (int) shown.size(), animate, entry);
    if (sortPanel->isOpen()) {
        app->getRail()->setHints(SortPanel::hints());
    }
}

void LibraryPage::resort() {
    const int kept = items[level].empty() ? -1 : items[level][(size_t) at[level]];
    build(level);
    for (size_t i = 0; i < items[level].size(); i++) {
        if (items[level][i] == kept) {
            at[level] = (int) i;
        }
    }
    select(at[level], false);
}

void LibraryPage::openView(int next) {
    ViewSettings &view = app->getView();
    view.view = next;
    view.save();
    level = 0;
    at[0] = at[1] = at[2] = 0;
    build(0);
    select(0, false);
}

void LibraryPage::onControl(Control control) {
    if (control == Control::Sort) {
        if (!items[level].empty()) {
            sortPanel->open(kind(), app->getView().sort(kind()));
            select(at[level], false);
        }
    } else {
        openView(control == Control::Artists ? 0 : control == Control::Albums ? 1 : 2);
    }
}

void LibraryPage::activate() {
    Player &player = app->getPlayer();
    if (items[level].empty()) {
        if (player.getSongs().empty()) {
            player.findMusic();
        }
        return;
    }
    const int item = items[level][(size_t) at[level]];
    switch (kind()) {
        case ListKind::Artists:
            artist = item;
            break;
        case ListKind::ArtistAlbums:
            artistAlbum = item;
            break;
        case ListKind::AllAlbums:
            anyAlbum = item;
            break;
        case ListKind::Folders:
            folder = item;
            break;
        default: {
            const bool already = item == player.getCurrent() && !player.isPaused();
            player.playSongs(items[level], at[level]);
            if (already) {
                app->openItem(NavRail::Item::Visuals);
            }
            return;
        }
    }
    level++;
    at[level] = 0;
    build(level);
    select(0, false);
}

void LibraryPage::goUp() {
    if (level > 0) {
        level--;
        select(at[level], false);
    } else {
        app->getRail()->focus();
    }
}

void LibraryPage::onKeys(unsigned int pressed, unsigned int held) {
    const int page = list->pageSize();
    if (sortPanel->isOpen()) {
        if (sortPanel->onKeys(pressed, held, app->getView().sort(kind()))) {
            app->getView().save();
            resort();
        } else if (!sortPanel->isOpen()) {
            select(at[level], false);
        }
    } else if (handleSides(pressed, held)) {
        return;
    } else if (held & Input::Key::Up) {
        select(at[level] - 1, true);
    } else if (held & Input::Key::Down) {
        select(at[level] + 1, true);
    } else if (held & Input::Key::Fire5) {
        select(at[level] - page, true);
    } else if (held & Input::Key::Fire6) {
        select(at[level] + page, true);
    } else if (pressed & Input::Key::Fire1) {
        activate();
    } else if (pressed & Input::Key::Fire2) {
        goUp();
    }
}
