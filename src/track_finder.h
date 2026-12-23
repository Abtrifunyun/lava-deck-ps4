#ifndef SPIN_TRACK_FINDER_H
#define SPIN_TRACK_FINDER_H

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "song_tags.h"

class TrackFinder {
public:
    ~TrackFinder();

    void setCacheFile(const std::string &file) { cacheFile = file; }

    void start();

    void stop();

    bool take(std::vector<std::string> &tracks);

    bool takeTags(std::vector<SongTags> &tags);

    int tagsDone() const { return done; }

    int tagsTotal() const { return total; }

    static bool naturalLess(const std::string &a, const std::string &b);

    static std::string titleFromPath(const std::string &path);

    static std::string infoFromPath(const std::string &path);

    static std::string kindFromPath(const std::string &path);

    static bool isFolder(const std::string &path);

    static bool list(const std::string &folder, std::vector<std::string> &folders, std::vector<std::string> &files);

private:
    void run();

    void readTags(const std::vector<std::string> &paths);

    void scan(const std::string &folder, int depth, std::vector<std::string> &found);

    std::thread worker;
    std::mutex mutex;
    std::atomic<bool> stopping{false};
    std::atomic<int> done{0}, total{0};
    bool ready = false, tagsReady = false;
    std::vector<std::string> result;
    std::vector<SongTags> tagResult;
    std::string cacheFile;
};

#endif
