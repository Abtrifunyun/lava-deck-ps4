#include "themes.h"
#include "track_finder.h"
#include "zip_file.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <dirent.h>
#include <fstream>
#include <iterator>
#include <map>
#include <sys/stat.h>

static const char *USB_FOLDER = "/Lava Deck Themes";
static const size_t MAX_FILE = 16 * 1024 * 1024;

static std::string driveFolder(int slot) {
    return "/mnt/usb" + std::to_string(slot) + USB_FOLDER;
}

static std::vector<std::string> zipsIn(const std::string &folder, const std::string &word) {
    std::vector<std::string> found;
    if (DIR *dir = opendir(folder.c_str())) {
        while (struct dirent *entry = readdir(dir)) {
            std::string name = entry->d_name;
            std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return std::tolower(c); });
            if (name[0] != '.' && name.size() > 4 && name.compare(name.size() - 4, 4, ".zip") == 0 &&
                name.find(word) != std::string::npos) {
                found.push_back(folder + "/" + entry->d_name);
            }
        }
        closedir(dir);
    }
    std::sort(found.begin(), found.end());
    return found;
}

static std::string readText(const std::string &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

static bool writeFile(const std::string &file, const std::string &data) {
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(data.data(), (std::streamsize) data.size());
    out.flush();
    return (bool) out;
}

Themes::Themes(const std::string &appFolder, const std::string &saveFolder)
        : freeFolder(appFolder + "themes"), ownFolder(saveFolder + "/themes") {
    std::ifstream in(appFolder + "support.txt");
    std::getline(in, supportLink);
    while (!supportLink.empty() && (supportLink.back() == '\r' || supportLink.back() == ' ')) {
        supportLink.pop_back();
    }
    mkdir(ownFolder.c_str(), 0777);
    scan();
    added = 0;
}

std::string Themes::look() const {
    std::string text;
    std::vector<std::string> zips = zipsIn(ownFolder, ""), folders, files;
    for (int slot = 0; slot < 8; slot++) {
        text += TrackFinder::isFolder(driveFolder(slot)) ? "1" : "0";
        for (const std::string &file: zipsIn("/mnt/usb" + std::to_string(slot), "lava-deck")) {
            zips.push_back(file);
        }
    }
    for (const std::string &file: zips) {
        struct stat info{};
        stat(file.c_str(), &info);
        text += "|" + file + ":" + std::to_string((long long) info.st_size);
    }
    TrackFinder::list(ownFolder, folders, files);
    for (const std::string &name: folders) {
        struct stat info{};
        if (stat((ownFolder + "/" + name + "/theme.txt").c_str(), &info) == 0) {
            text += "|" + name + ":" + std::to_string((long long) info.st_size);
        }
    }
    return text;
}

bool Themes::changed() const {
    return look() != seen;
}

int Themes::takeNew() {
    const int count = added;
    added = 0;
    return count;
}

int Themes::unpack(const std::string &file) {
    ZipFile zip;
    if (!zip.open(file)) {
        return -1;
    }
    std::map<std::string, std::map<std::string, const ZipFile::Entry *>> found;
    for (const ZipFile::Entry &entry: zip.getEntries()) {
        const auto slash = entry.name.rfind('/');
        if (slash == std::string::npos || slash == 0 || slash + 1 == entry.name.size()) {
            continue;
        }
        const auto before = entry.name.rfind('/', slash - 1);
        const std::string id = entry.name.substr(before == std::string::npos ? 0 : before + 1,
                                                 slash - (before == std::string::npos ? 0 : before + 1));
        const std::string name = entry.name.substr(slash + 1);
        const auto plain = [](const std::string &text) {
            return !text.empty() && text[0] != '.' && std::all_of(text.begin(), text.end(), [](unsigned char c) {
                return std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == ' ';
            });
        };
        const std::string kind = name.substr(name.rfind('.') == std::string::npos ? 0 : name.rfind('.'));
        if (plain(id) && plain(name) && (name == "theme.txt" || kind == ".png" || kind == ".jpg")) {
            found[id][name] = &entry;
        }
    }
    int count = 0;
    bool failed = false;
    for (const auto &each: found) {
        const auto text = each.second.find("theme.txt");
        const std::string folder = ownFolder + "/" + each.first;
        std::string wanted;
        if (text == each.second.end()) {
            continue;
        }
        if (!zip.read(*text->second, wanted)) {
            failed = true;
            continue;
        }
        bool different = wanted != readText(folder + "/theme.txt");
        mkdir(folder.c_str(), 0777);
        bool good = true;
        for (const auto &part: each.second) {
            std::string data;
            if (part.first == "theme.txt") {
                continue;
            }
            if (!zip.read(*part.second, data)) {
                good = false;
            } else if (data != readText(folder + "/" + part.first)) {
                different = true;
                good = writeFile(folder + "/" + part.first, data) && good;
            }
        }
        if (!different) {
            continue;
        }
        if (good && writeFile(folder + "/theme.txt", wanted)) {
            count++;
        } else {
            failed = true;
        }
    }
    printf("Themes: %d unpacked from %s%s\n", count, file.c_str(), failed ? ", some could not be written" : "");
    return failed ? -1 : count;
}

const Themes::Item *Themes::find(const std::string &id) const {
    for (const Item &item: items) {
        if (item.theme.id == id) {
            return &item;
        }
    }
    return nullptr;
}

void Themes::put(const std::string &folder, Place place) {
    Item next{{}, place, folder};
    if (!next.theme.read(folder)) {
        return;
    }
    for (Item &item: items) {
        if (item.theme.id == next.theme.id) {
            const bool same = place == Place::Usb && item.place == Place::Installed &&
                              readText(folder + "/theme.txt") == readText(item.folder + "/theme.txt");
            if (item.place != Place::Free && !same) {
                item = next;
            }
            return;
        }
    }
    items.push_back(next);
}

void Themes::scan() {
    seen = look();
    bool unpacked = false;
    for (const std::string &file: zipsIn(ownFolder, "")) {
        const int count = unpack(file);
        if (count >= 0) {
            added += count;
            unpacked = std::remove(file.c_str()) == 0 || unpacked;
        }
    }
    for (int slot = 0; slot < 8; slot++) {
        for (const std::string &file: zipsIn("/mnt/usb" + std::to_string(slot), "lava-deck")) {
            const int count = unpack(file);
            added += std::max(0, count);
            unpacked = count > 0 || unpacked;
        }
    }
    if (unpacked) {
        seen = look();
    }
    items.clear();
    std::ifstream in(freeFolder + "/index.txt");
    for (std::string line; std::getline(in, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
            line.pop_back();
        }
        if (!line.empty()) {
            put(freeFolder + "/" + line, Place::Free);
            if (!items.empty() && items.back().theme.id == line && items.back().theme.supporter) {
                items.back().place = Place::Locked;
            }
        }
    }
    std::vector<std::string> folders, files;
    if (TrackFinder::list(ownFolder, folders, files)) {
        for (const std::string &name: folders) {
            put(ownFolder + "/" + name, Place::Installed);
        }
    }
    for (int slot = 0; slot < 8; slot++) {
        folders.clear();
        if (TrackFinder::list(driveFolder(slot), folders, files)) {
            for (const std::string &name: folders) {
                put(driveFolder(slot) + "/" + name, Place::Usb);
            }
        }
    }
    std::stable_sort(items.begin(), items.end(), [](const Item &a, const Item &b) {
        return a.place != Place::Locked && b.place == Place::Locked;
    });
}

static bool copyFile(const std::string &from, const std::string &to) {
    const std::string data = readText(from);
    return !data.empty() && data.size() <= MAX_FILE && writeFile(to, data);
}

bool Themes::install(const std::string &id) {
    const Item *found = find(id);
    if (!found || found->place != Place::Usb) {
        return false;
    }
    const Item item = *found;
    const std::string to = ownFolder + "/" + id;
    mkdir(to.c_str(), 0777);
    for (const char *extra: {"icon.png", "preview.jpg"}) {
        copyFile(item.folder + "/" + extra, to + "/" + extra);
    }
    bool good = true;
    if (!item.theme.picture.empty()) {
        good = copyFile(item.theme.picture, to + item.theme.picture.substr(item.theme.picture.rfind('/')));
    }
    good = good && copyFile(item.folder + "/theme.txt", to + "/theme.txt");
    printf("Themes: %s %s\n", id.c_str(), good ? "installed" : "could not be installed");
    scan();
    return good;
}
