#ifndef SPIN_PCM_FEED_H
#define SPIN_PCM_FEED_H

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class PcmFeed {
public:
    static const int RATE = 44100;

    PcmFeed() = default;

    ~PcmFeed();

    void open(const std::string &path);

    void close();

    size_t pull(double position, std::vector<int16_t> &stereo);

private:
    void run(std::string path);

    std::thread worker;
    std::mutex mutex;
    std::condition_variable wake;
    std::atomic<bool> stopping{false};
    std::atomic<double> wanted{0};
    std::vector<int16_t> buffer;
    int64_t bufferStart = -1;
    int64_t lastEnd = -1;
};

class SmoothClock {
public:
    double update(double reported, double now, bool running, double loopLength = 0);

    void reset();

private:
    double value = -1;
    double last = 0;
};

#endif
