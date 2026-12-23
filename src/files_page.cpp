#include "files_page.h"
#include "spin_app.h"

#include <algorithm>

using namespace c2d;

static std::string lastPart(const std::string &path) {
    const auto slash = path.rfind('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

FilesPage::FilesPage(SpinApp *a) : ListPage(a, "FILES", false, false) {
}

std::string FilesPage::songPath() const {
    const std::string path = index < (int) items.size() ? items[(size_t) index].path : "";
    return app->getPlayer().findSong(path) >= 0 ? path : "";
}

void FilesPage::open() {
    const std::string selected = index < (int) items.size() ? items[(size_t) index].name : "";
    if (path.empty() || !showFolder(path, selected)) {
        showPlaces(root);
    }
}

void FilesPage::refresh(double) {
    const Player &player = app->getPlayer();
    if (player.getSongVersion() != songVersion || player.isPaused() != wasPaused ||
        player.getListVersion() != listVersion) {
        listVersion = player.getListVersion();
        select(index, false);
    }
    playing->refresh();
}

void FilesPage::showPlaces(const std::string &selectPath) {
    path.clear();
    items.clear();
    for (int slot = 0; slot < 8; slot++) {
        const std::string drive = "/mnt/usb" + std::to_string(slot);
        if (TrackFinder::isFolder(drive)) {
            items.push_back({slot == 0 ? "USB drive" : "USB drive " + std::to_string(slot + 1), drive, drive, true});
        }
    }
    if (TrackFinder::isFolder("/data/Music")) {
        items.push_back({"Music on the PS4", "/data/Music", "/data/Music", true});
    }
    if (TrackFinder::isFolder("/data")) {
        items.push_back({"PS4 storage", "/data", "/data", true});
    }
    int at = 0;
    for (size_t i = 0; i < items.size(); i++) {
        if (items[i].path == selectPath) {
            at = (int) i;
        }
    }
    select(at, false);
}

bool FilesPage::showFolder(const std::string &folder, const std::string &selectName) {
    std::vector<std::string> folders, files;
    if (!TrackFinder::list(folder, folders, files)) {
        return false;
    }
    path = folder;
    items.clear();
    for (auto &name: folders) {
        items.push_back({name, folder + "/" + name, "Folder", true});
    }
    for (auto &name: files) {
        items.push_back({name, folder + "/" + name, TrackFinder::kindFromPath(name), false});
    }
    int at = 0;
    for (size_t i = 0; i < items.size(); i++) {
        if (items[i].name == selectName) {
            at = (int) i;
        }
    }
    select(at, false);
    return true;
}

std::string FilesPage::locationText() const {
    if (path.empty()) {
        return "FILES";
    }
    std::vector<std::string> parts;
    std::string rest = path.substr(root.size());
    while (!rest.empty()) {
        const auto slash = rest.find('/', 1);
        parts.push_back(rest.substr(1, slash == std::string::npos ? std::string::npos : slash - 1));
        rest = slash == std::string::npos ? "" : rest.substr(slash);
    }
    std::string text = "FILES   " + rootName;
    const size_t first = parts.size() > 3 ? parts.size() - 2 : 0;
    if (first > 0) {
        text += "  /  ...";
    }
    for (size_t i = first; i < parts.size(); i++) {
        text += "  /  " + parts[i];
    }
    return text;
}

void FilesPage::select(int i, bool animate) {
    const Player &player = app->getPlayer();
    songVersion = player.getSongVersion();
    wasPaused = player.isPaused();
    const std::string &now = player.getPlayingPath();
    if (items.empty()) {
        index = 0;
        list->show(0, 0, false, nullptr);
        setHeader(locationText(), path.empty() ? "Nothing to browse" : lastPart(path), "Empty");
        showMessage("No songs or folders in here.");
        showHints("");
        return;
    }
    showMessage("");
    index = std::max(0, std::min(i, (int) items.size() - 1));
    const Item &item = items[(size_t) index];
    const auto &songs = player.getSongs();
    const auto entry = [&](int at) {
        const Item &each = items[(size_t) at];
        const bool inside = each.folder ? now.compare(0, each.path.size() + 1, each.path + "/") == 0 : now == each.path;
        const int known = each.folder ? -1 : player.findSong(each.path);
        return ListView::Entry{each.folder ? each.name : known >= 0 ? songs[(size_t) known].title
                                                                    : TrackFinder::titleFromPath(each.name),
                               known >= 0 ? songs[(size_t) known].info : each.info, !now.empty() && inside,
                               each.folder ? ListView::Icon::Folder : ListView::Icon::None, {},
                               known >= 0 && player.getFavorites().has(each.path), known >= 0};
    };
    const ListView::Entry chosen = entry(index);
    setHeader(locationText(), chosen.title,
              chosen.info + "   |   " + std::to_string(index + 1) + " / " + std::to_string(items.size()));
    showHints(item.folder ? "Open" : "Play");
    list->show(index, (int) items.size(), animate, entry);
}

void FilesPage::activate() {
    if (items.empty()) {
        return;
    }
    const Item item = items[(size_t) index];
    Player &player = app->getPlayer();
    if (item.folder) {
        if (path.empty()) {
            root = item.path;
            rootName = item.name;
        }
        if (!showFolder(item.path, "")) {
            showPlaces(root);
        }
    } else {
        const bool already = item.path == player.getPlayingPath() && !player.isPaused();
        std::vector<Player::Song> songs;
        int at = 0;
        for (auto &each: items) {
            if (!each.folder) {
                if (each.path == item.path) {
                    at = (int) songs.size();
                }
                const int known = player.findSong(each.path);
                if (known >= 0) {
                    songs.push_back(player.getSongs()[(size_t) known]);
                } else {
                    Player::Song song;
                    song.path = each.path;
                    song.title = TrackFinder::titleFromPath(each.name);
                    song.info = TrackFinder::infoFromPath(each.path);
                    songs.push_back(song);
                }
            }
        }
        player.playFiles(songs, at);
        if (already) {
            app->openItem(NavRail::Item::Visuals);
        }
    }
}

void FilesPage::goUp() {
    if (path.empty()) {
        app->getRail()->focus();
    } else if (path == root || !showFolder(path.substr(0, path.rfind('/')), lastPart(path))) {
        showPlaces(root);
    }
}

void FilesPage::onKeys(unsigned int pressed, unsigned int held) {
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
    } else if (pressed & Input::Key::Fire2) {
        goUp();
    }
}
