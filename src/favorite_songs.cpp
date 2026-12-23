#include "favorite_songs.h"
#include "save_file.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <vector>

std::string songKey(const std::string &path) {
    const std::string usb = "/mnt/usb";
    if (path.size() > usb.size() && path.compare(0, usb.size(), usb) == 0 &&
        std::isdigit((unsigned char) path[usb.size()])) {
        return usb + path.substr(usb.size() + 1);
    }
    return path;
}

void FavoriteSongs::load() {
    std::ifstream in(file);
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        if (!line.empty()) {
            songs[songKey(line)] = ++last;
        }
    }
}

bool FavoriteSongs::reload() {
    if (!std::ifstream(file)) {
        return false;
    }
    std::unordered_map<std::string, int> before;
    before.swap(songs);
    last = 0;
    load();
    return songs.size() != before.size() || std::any_of(songs.begin(), songs.end(), [&](const auto &song) {
        return before.count(song.first) == 0;
    });
}

void FavoriteSongs::save() const {
    std::vector<std::pair<int, std::string>> lines;
    for (const auto &song: songs) {
        lines.emplace_back(song.second, song.first);
    }
    std::sort(lines.begin(), lines.end());
    const std::string part = file + ".part";
    {
        std::ofstream out(part, std::ios::trunc);
        for (const auto &line: lines) {
            out << line.second << "\n";
        }
        out.flush();
        if (!out) {
            printf("Favorites: could not save\n");
            return;
        }
    }
    replaceFile(part, file);
}

bool FavoriteSongs::toggle(const std::string &path) {
    const std::string key = songKey(path);
    const bool added = songs.emplace(key, last + 1).second;
    if (added) {
        last++;
    } else {
        songs.erase(key);
    }
    save();
    return added;
}

int FavoriteSongs::orderOf(const std::string &path) const {
    const auto found = songs.find(songKey(path));
    return found == songs.end() ? 0 : found->second;
}
