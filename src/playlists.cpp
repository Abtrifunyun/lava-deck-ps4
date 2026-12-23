#include "playlists.h"
#include "favorite_songs.h"
#include "save_file.h"
#include "track_finder.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <dirent.h>
#include <fstream>
#include <sys/stat.h>

static const size_t LONGEST_NAME = 40;

static std::string lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return (char) std::tolower(c); });
    return text;
}

std::string Playlists::cleanName(const std::string &name) {
    std::string out;
    for (const char c: name) {
        const bool bad = (unsigned char) c < 32 || std::string("/\\:*?\"<>|").find(c) != std::string::npos;
        out += bad ? ' ' : c;
    }
    const size_t from = out.find_first_not_of(" ."), to = out.find_last_not_of(" .");
    if (from == std::string::npos) {
        return "";
    }
    out = out.substr(from, to - from + 1);
    if (out.size() > LONGEST_NAME) {
        size_t end = LONGEST_NAME;
        while (end > 0 && ((unsigned char) out[end] & 0xC0) == 0x80) {
            end--;
        }
        out = cleanName(out.substr(0, end));
    }
    return out;
}

void Playlists::load() {
    lists.clear();
    version++;
    DIR *dir = opendir(folder.c_str());
    if (!dir) {
        return;
    }
    while (struct dirent *entry = readdir(dir)) {
        const std::string file = entry->d_name;
        const size_t dot = file.rfind('.');
        const std::string kind = dot == std::string::npos ? "" : lower(file.substr(dot));
        if (dot == 0 || (kind != ".m3u8" && kind != ".m3u")) {
            continue;
        }
        List list{file.substr(0, dot), folder + "/" + file, {}};
        std::ifstream in(list.file);
        for (std::string line; std::getline(in, line);) {
            if (line.compare(0, 3, "\xEF\xBB\xBF") == 0) {
                line.erase(0, 3);
            }
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
                line.pop_back();
            }
            if (!line.empty() && line[0] != '#') {
                list.songs.push_back(songKey(line));
            }
        }
        lists.push_back(list);
    }
    closedir(dir);
    place("");
    printf("Playlists: %zu\n", lists.size());
}

int Playlists::place(const std::string &file) {
    std::sort(lists.begin(), lists.end(), [](const List &a, const List &b) {
        return TrackFinder::naturalLess(a.name, b.name);
    });
    for (size_t i = 0; i < lists.size(); i++) {
        if (lists[i].file == file) {
            return (int) i;
        }
    }
    return -1;
}

int Playlists::findName(const std::string &name) const {
    for (size_t i = 0; i < lists.size(); i++) {
        if (lower(lists[i].name) == lower(name)) {
            return (int) i;
        }
    }
    return -1;
}

bool Playlists::save(const List &list) const {
    const std::string part = list.file + ".part";
    {
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        out << "#EXTM3U\n";
        for (const std::string &song: list.songs) {
            out << song << "\n";
        }
        out.flush();
        if (!out) {
            printf("Playlists: could not save %s\n", list.name.c_str());
            std::remove(part.c_str());
            return false;
        }
    }
    return replaceFile(part, list.file);
}

int Playlists::create(const std::string &wanted) {
    const std::string name = cleanName(wanted);
    if (name.empty() || findName(name) >= 0) {
        return -1;
    }
    mkdir(folder.c_str(), 0777);
    const List list{name, folder + "/" + name + ".m3u8", {}};
    if (!save(list)) {
        return -1;
    }
    lists.push_back(list);
    version++;
    return place(list.file);
}

bool Playlists::rename(int index, const std::string &wanted) {
    const std::string name = cleanName(wanted);
    const int same = findName(name);
    if (index < 0 || index >= (int) lists.size() || name.empty() || (same >= 0 && same != index)) {
        return false;
    }
    List &list = lists[(size_t) index];
    if (name == list.name) {
        return true;
    }
    const std::string file = folder + "/" + name + list.file.substr(list.file.rfind('.'));
    if (std::rename(list.file.c_str(), file.c_str()) != 0) {
        return false;
    }
    list.name = name;
    list.file = file;
    version++;
    place(file);
    return true;
}

bool Playlists::remove(int index) {
    if (index < 0 || index >= (int) lists.size() || std::remove(lists[(size_t) index].file.c_str()) != 0) {
        return false;
    }
    lists.erase(lists.begin() + index);
    version++;
    return true;
}

bool Playlists::has(int index, const std::string &song) const {
    const std::vector<std::string> &songs = lists[(size_t) index].songs;
    return std::find(songs.begin(), songs.end(), songKey(song)) != songs.end();
}

bool Playlists::toggle(int index, const std::string &song) {
    List &list = lists[(size_t) index];
    const std::vector<std::string> before = list.songs;
    const std::string key = songKey(song);
    const bool added = !has(index, song);
    if (added) {
        list.songs.push_back(key);
    } else {
        list.songs.erase(std::remove(list.songs.begin(), list.songs.end(), key), list.songs.end());
    }
    if (!save(list)) {
        list.songs = before;
        return !added;
    }
    version++;
    return added;
}
