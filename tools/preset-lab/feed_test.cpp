#include "../../src/pcm_feed.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

static std::vector<int16_t> wav;

static double match(const std::vector<int16_t> &got, int64_t end) {
    const int64_t start = end - (int64_t) got.size() / 2;
    double best = -1;
    for (int shift = -64; shift <= 64; shift++) {
        double ab = 0, aa = 0, bb = 0;
        for (size_t i = 0; i < got.size(); i++) {
            const int64_t at = (start + shift) * 2 + (int64_t) i;
            if (at < 0 || at >= (int64_t) wav.size()) continue;
            ab += (double) got[i] * wav[at];
            aa += (double) got[i] * got[i];
            bb += (double) wav[at] * wav[at];
        }
        if (aa > 0 && bb > 0) best = std::max(best, ab / std::sqrt(aa * bb));
    }
    return best;
}

static void play(PcmFeed &feed, const char *name, double from, double length) {
    using clock = std::chrono::steady_clock;
    std::vector<int16_t> got;
    const auto begin = clock::now();
    size_t total = 0;
    int empty = 0, checked = 0, bad = 0, frame = 0;
    double worst = 1, firstData = -1;
    for (;; frame++) {
        std::this_thread::sleep_until(begin + std::chrono::microseconds((int64_t) (frame * 1e6 / 60)));
        const double t = std::chrono::duration<double>(clock::now() - begin).count();
        if (t > length) break;
        const size_t frames = feed.pull(from + t, got);
        total += frames;
        if (frames == 0) { empty++; continue; }
        if (firstData < 0) firstData = t;
        if (frames > 200 && frame % 7 == 0) {
            const double m = match(got, (int64_t) ((from + t) * PcmFeed::RATE));
            worst = std::min(worst, m);
            checked++;
            bad += m < 0.95;
        }
    }
    printf("%-26s %6.0f samples/s, first after %.3f s, %d empty of %d frames, worst match %.3f, %d of %d off\n", name,
           total / length, firstData, empty, frame, worst, bad, checked);
}

int main(int argc, char **argv) {
    std::ifstream in(argv[1], std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(in)), {});
    wav.resize((bytes.size() - 44) / 2);
    memcpy(wav.data(), bytes.data() + 44, wav.size() * 2);
    const double duration = wav.size() / 2.0 / PcmFeed::RATE;
    for (int i = 2; i < argc; i++) {
        printf("-- %s\n", argv[i]);
        PcmFeed feed;
        feed.open(argv[i]);
        play(feed, "from the start", 0, 5);
        play(feed, "jump forward to 40 s", 40, 3);
        play(feed, "jump back to 10 s", 10, 3);
        play(feed, "up to the end", duration - 2, 2);
        play(feed, "loop back to the start", 0, 3);
        feed.open(argv[i]);
        play(feed, "reopened", 0, 2);
    }
    PcmFeed broken;
    broken.open("does-not-exist.mp3");
    play(broken, "missing file", 0, 0.5);
    SmoothClock clock;
    double worst = 0, backwards = 0, previous = -1;
    for (int f = 0; f < 1200; f++) {
        const double now = f / 60.0, reported = std::floor(now / 0.046) * 0.046;
        const double value = clock.update(reported, now, true);
        if (f > 120) worst = std::max(worst, std::fabs(value - (now - 0.023)));
        if (value < previous) backwards++;
        previous = value;
    }
    printf("smooth clock: worst error %.1f ms, %.0f steps back\n", worst * 1000, backwards);
    return 0;
}
