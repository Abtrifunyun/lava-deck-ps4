#include "track_finder.h"
#include "save_file.h"

#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <unordered_map>

static const size_t MAX_TRACKS = 20000;
static const int MAX_DEPTH = 8;

static bool isMusic(const std::string &name) {
    static const char *extensions[] = {".mp3", ".flac", ".m4a", ".aac", ".ogg", ".opus", ".wav", ".wma", ".aif",
                                       ".aiff", ".ape", ".wv", ".alac"};
    auto dot = name.rfind('.');
    if (dot == std::string::npos) {
        return false;
    }
    std::string extension = name.substr(dot);
    std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return std::tolower(c); });
    for (auto *known: extensions) {
        if (extension == known) {
            return true;
        }
    }
    return false;
}

bool TrackFinder::naturalLess(const std::string &a, const std::string &b) {
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (std::isdigit((unsigned char) a[i]) && std::isdigit((unsigned char) b[j])) {
            size_t x = i, y = j;
            while (x < a.size() && a[x] == '0') x++;
            while (y < b.size() && b[y] == '0') y++;
            size_t p = x, q = y;
            while (p < a.size() && std::isdigit((unsigned char) a[p])) p++;
            while (q < b.size() && std::isdigit((unsigned char) b[q])) q++;
            if (p - x != q - y) {
                return p - x < q - y;
            }
            int order = a.compare(x, p - x, b, y, q - y);
            if (order != 0) {
                return order < 0;
            }
            i = p;
            j = q;
            continue;
        }
        int ca = std::tolower((unsigned char) a[i]), cb = std::tolower((unsigned char) b[j]);
        if (ca != cb) {
            return ca < cb;
        }
        i++;
        j++;
    }
    return a.size() - i < b.size() - j;
}

static bool isHidden(const std::string &name) {
    return name.empty() || name[0] == '.' || name[0] == '$' || name == "System Volume Information";
}

TrackFinder::~TrackFinder() {
    stop();
}

void TrackFinder::stop() {
    stopping = true;
    if (worker.joinable()) {
        worker.join();
    }
}

void TrackFinder::start() {
    stop();
    stopping = false;
    {
        std::lock_guard<std::mutex> lock(mutex);
        ready = tagsReady = false;
    }
    done = total = 0;
    worker = std::thread(&TrackFinder::run, this);
}

void TrackFinder::scan(const std::string &folder, int depth, std::vector<std::string> &found) {
    DIR *dir = opendir(folder.c_str());
    if (!dir) {
        if (depth == 0) {
            printf("TrackFinder: %s: %s\n", folder.c_str(), strerror(errno));
        }
        return;
    }
    std::vector<std::string> folders;
    while (struct dirent *entry = readdir(dir)) {
        if (stopping || found.size() >= MAX_TRACKS) {
            break;
        }
        std::string name = entry->d_name;
        if (isHidden(name)) {
            continue;
        }
        std::string path = folder + "/" + name;
        if (isMusic(name)) {
            found.push_back(path);
            continue;
        }
        struct stat info{};
        if (depth < MAX_DEPTH && stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode)) {
            folders.push_back(path);
        }
    }
    closedir(dir);
    for (auto &sub: folders) {
        scan(sub, depth + 1, found);
    }
}

void TrackFinder::run() {
    std::vector<std::string> found;
    for (int slot = 0; slot < 8 && !stopping; slot++) {
        size_t before = found.size();
        std::string root = "/mnt/usb" + std::to_string(slot);
        scan(root, 0, found);
        if (found.size() > before) {
            printf("TrackFinder: %zu tracks on %s\n", found.size() - before, root.c_str());
        }
    }
    scan("/data/Music", 0, found);
    std::sort(found.begin(), found.end(), naturalLess);
    printf("TrackFinder: %zu tracks in total\n", found.size());
    {
        std::lock_guard<std::mutex> lock(mutex);
        result = found;
        ready = true;
    }
    readTags(found);
}

struct Cached {
    long long size = 0;
    long long changed = 0;
    SongTags tags;
};

static std::vector<std::string> split(const std::string &line) {
    std::vector<std::string> fields;
    size_t start = 0;
    while (true) {
        const auto tab = line.find('\t', start);
        fields.push_back(line.substr(start, tab == std::string::npos ? std::string::npos : tab - start));
        if (tab == std::string::npos) {
            return fields;
        }
        start = tab + 1;
    }
}

void TrackFinder::readTags(const std::vector<std::string> &paths) {
    using clock = std::chrono::steady_clock;
    const auto begin = clock::now();
    std::unordered_map<std::string, Cached> cache;
    if (!cacheFile.empty()) {
        std::ifstream in(cacheFile);
        for (std::string line; std::getline(in, line);) {
            const std::vector<std::string> f = split(line);
            if (f.size() != 11) {
                continue;
            }
            Cached entry;
            entry.size = atoll(f[1].c_str());
            entry.changed = atoll(f[2].c_str());
            entry.tags.seconds = atoll(f[3].c_str()) / 1000.0;
            entry.tags.year = atoi(f[4].c_str());
            entry.tags.disc = atoi(f[5].c_str());
            entry.tags.track = atoi(f[6].c_str());
            entry.tags.title = f[7];
            entry.tags.artist = f[8];
            entry.tags.albumArtist = f[9];
            entry.tags.album = f[10];
            cache[f[0]] = entry;
        }
    }

    total = (int) paths.size();
    std::vector<SongTags> tags(paths.size());
    std::vector<Cached> seen(paths.size());
    size_t fresh = 0, unreadable = 0;
    for (size_t i = 0; i < paths.size() && !stopping; i++) {
        struct stat info{};
        if (stat(paths[i].c_str(), &info) == 0) {
            seen[i].size = (long long) info.st_size;
            seen[i].changed = (long long) info.st_mtime;
        }
        const auto known = cache.find(paths[i]);
        if (known != cache.end() && known->second.size == seen[i].size && known->second.changed == seen[i].changed) {
            tags[i] = known->second.tags;
        } else {
            fresh++;
            if (!readSongTags(paths[i], tags[i], &stopping)) {
                unreadable++;
            }
        }
        tags[i].added = seen[i].changed;
        seen[i].tags = tags[i];
        done = (int) i + 1;
    }
    if (stopping) {
        return;
    }
    printf("TrackFinder: details of %zu songs in %.1f s, %zu read from the files, %zu unreadable\n", paths.size(),
           std::chrono::duration<double>(clock::now() - begin).count(), fresh, unreadable);
    const size_t cachedBefore = cache.size();
    for (const std::string &path: paths) {
        cache.erase(path);
    }
    for (auto it = cache.begin(); it != cache.end();) {
        const std::string &path = it->first;
        const bool driveAway = path.rfind("/mnt/usb", 0) == 0 && !isFolder(path.substr(0, path.find('/', 5)));
        it = driveAway ? std::next(it) : cache.erase(it);
    }
    if (!cacheFile.empty() && (fresh > 0 || cachedBefore != paths.size() + cache.size())) {
        const std::string part = cacheFile + ".part";
        {
            std::ofstream out(part, std::ios::trunc);
            for (size_t i = 0; i < paths.size(); i++) {
                const SongTags &t = seen[i].tags;
                out << paths[i] << '\t' << seen[i].size << '\t' << seen[i].changed << '\t' << (long long) (t.seconds * 1000)
                    << '\t' << t.year << '\t' << t.disc << '\t' << t.track << '\t' << t.title << '\t' << t.artist << '\t'
                    << t.albumArtist << '\t' << t.album << '\n';
            }
            for (const auto &kept: cache) {
                const SongTags &t = kept.second.tags;
                out << kept.first << '\t' << kept.second.size << '\t' << kept.second.changed << '\t'
                    << (long long) (t.seconds * 1000) << '\t' << t.year << '\t' << t.disc << '\t' << t.track << '\t'
                    << t.title << '\t' << t.artist << '\t' << t.albumArtist << '\t' << t.album << '\n';
            }
            out.flush();
            if (!out) {
                printf("TrackFinder: could not save the song details\n");
                out.close();
                std::remove(part.c_str());
            }
        }
        if (std::ifstream(part).good()) {
            replaceFile(part, cacheFile);
        }
    }
    std::lock_guard<std::mutex> lock(mutex);
    tagResult = std::move(tags);
    tagsReady = true;
}

bool TrackFinder::takeTags(std::vector<SongTags> &tags) {
    std::lock_guard<std::mutex> lock(mutex);
    if (!tagsReady) {
        return false;
    }
    tagsReady = false;
    tags = std::move(tagResult);
    return true;
}

bool TrackFinder::take(std::vector<std::string> &tracks) {
    std::lock_guard<std::mutex> lock(mutex);
    if (!ready) {
        return false;
    }
    ready = false;
    tracks = std::move(result);
    return true;
}

std::string TrackFinder::titleFromPath(const std::string &path) {
    auto slash = path.rfind('/');
    std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
    auto dot = name.rfind('.');
    return dot == std::string::npos ? name : name.substr(0, dot);
}

std::string TrackFinder::infoFromPath(const std::string &path) {
    const auto slash = path.rfind('/');
    const std::string folder = slash == std::string::npos ? "" : path.substr(0, slash);
    const auto parent = folder.rfind('/');
    std::string info = parent == std::string::npos ? folder : folder.substr(parent + 1);
    if (folder.rfind("/mnt/usb", 0) == 0 && parent == 4) {
        info = "USB drive";
    }
    const std::string kind = kindFromPath(path);
    if (!kind.empty()) {
        info += (info.empty() ? "" : "   |   ") + kind;
    }
    return info;
}

std::string TrackFinder::kindFromPath(const std::string &path) {
    const auto slash = path.rfind('/');
    const auto dot = path.rfind('.');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) {
        return "";
    }
    std::string kind = path.substr(dot + 1);
    std::transform(kind.begin(), kind.end(), kind.begin(), [](unsigned char c) { return std::toupper(c); });
    return kind;
}

bool TrackFinder::isFolder(const std::string &path) {
    struct stat info{};
    return stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
}

bool TrackFinder::list(const std::string &folder, std::vector<std::string> &folders, std::vector<std::string> &files) {
    DIR *dir = opendir(folder.c_str());
    if (!dir) {
        return false;
    }
    while (struct dirent *entry = readdir(dir)) {
        const std::string name = entry->d_name;
        if (isHidden(name)) {
            continue;
        }
        if (isMusic(name)) {
            files.push_back(name);
        } else if (isFolder(folder + "/" + name)) {
            folders.push_back(name);
        }
    }
    closedir(dir);
    std::sort(folders.begin(), folders.end(), naturalLess);
    std::sort(files.begin(), files.end(), naturalLess);
    return true;
}
