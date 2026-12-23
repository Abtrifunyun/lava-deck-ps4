#ifndef SPIN_COVERS_H
#define SPIN_COVERS_H

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

struct CoverRequest {
    std::string key;
    std::string song;
    std::string saved;
    bool folderFirst = false;

    bool empty() const { return key.empty(); }
};

struct CoverTile {
    std::string file;
    std::vector<CoverRequest> from;
};

struct Cover {
    std::vector<uint8_t> small;
    std::vector<uint8_t> large;
};

class Covers {
public:
    Covers(int smallSize, int largeSize);

    ~Covers();

    void stop();

    bool find(const CoverRequest &request, std::shared_ptr<const Cover> &cover);

    bool hasLocal(const CoverRequest &request);

    void retryMissing();

    void forget(const std::string &prefix);

    void makeTiles(std::vector<CoverTile> next);

    unsigned int getEpoch() const { return epoch; }

    int getSmallSize() const { return smallSize; }

    int getLargeSize() const { return largeSize; }

private:
    struct Known {
        std::shared_ptr<const Cover> cover;
        unsigned long long used;
    };

    void run();

    bool readPicture(const CoverRequest &request, std::vector<uint8_t> &data);

    std::string folderPicture(const std::string &song);

    std::shared_ptr<const Cover> make(const std::vector<uint8_t> &data) const;

    bool makeTile(const CoverTile &tile);

    const int smallSize, largeSize;
    const size_t maxKnown;
    std::thread worker;
    std::mutex mutex, folderMutex;
    std::condition_variable wake;
    std::vector<CoverRequest> wanted;
    std::vector<CoverTile> tiles;
    int tilesMade = 0;
    std::unordered_map<std::string, Known> known;
    std::map<std::string, std::string> folderPictures;
    unsigned long long clock = 0;
    std::atomic<unsigned int> epoch{1};
    std::atomic<bool> stopping{false};
};

#endif
