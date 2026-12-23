#include "../../src/pcm_feed.h"
#include "../../src/sync_settings.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>

static std::vector<int16_t> wav;
static int bad = 0;

static void check(bool ok, const char *what) {
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    bad += !ok;
}

static double best_shift(const std::vector<int16_t> &got, int64_t end, int &shift_out) {
    const int64_t start = end - (int64_t) got.size() / 2;
    double best = -1;
    for (int shift = -400; shift <= 400; shift++) {
        double ab = 0, aa = 0, bb = 0;
        for (size_t i = 0; i < got.size(); i += 2) {
            const int64_t at = (start + shift) * 2 + (int64_t) i;
            if (at < 0 || at >= (int64_t) wav.size()) continue;
            ab += (double) got[i] * wav[at];
            aa += (double) got[i] * got[i];
            bb += (double) wav[at] * wav[at];
        }
        const double m = aa > 0 && bb > 0 ? ab / std::sqrt(aa * bb) : -1;
        if (m > best) {
            best = m;
            shift_out = shift;
        }
    }
    return best;
}

static void play(const char *file, int delay, bool loop, double from, double length) {
    using clock = std::chrono::steady_clock;
    std::remove("sync_play.txt");
    SyncSettings sync("sync_play.txt");
    sync.change(delay);
    const double duration = wav.size() / 2.0 / PcmFeed::RATE;
    PcmFeed feed;
    feed.open(file);
    std::vector<int16_t> got;
    SmoothClock smooth;
    int checked = 0, worst_shift = 0, frames = 0, empty = 0;
    double worst = 1;
    const auto begin = clock::now();
    for (;; frames++) {
        std::this_thread::sleep_until(begin + std::chrono::microseconds((int64_t) (frames * 1e6 / 60)));
        const double t = std::chrono::duration<double>(clock::now() - begin).count();
        if (t > length) break;
        double position = from + t;
        if (loop) position = std::fmod(position, duration);
        const double stepped = std::floor(position / 0.0427) * 0.0427 + 0.0213;
        const double heard = sync.heardPosition(smooth.update(stepped, t, true, loop ? duration : 0), duration, loop);
        const size_t count = feed.pull(heard, got);
        if (t < 0.7) continue;
        if (count == 0) { empty++; continue; }
        if (count > 300 && frames % 5 == 0 && heard > 0.1) {
            const double truth = std::fmod(position + 0.040 - sync.delay() / 1000.0 + duration, duration);
            int shift = 0;
            const double m = best_shift(got, (int64_t) (truth * PcmFeed::RATE), shift);
            worst = std::min(worst, m);
            if (std::abs(shift) > std::abs(worst_shift)) worst_shift = shift;
            checked++;
        }
    }
    char what[160];
    snprintf(what, sizeof what, "delay %+4d ms%s: %d checks, off by at most %.1f ms, match %.3f, %d empty frames",
             sync.delay(), loop ? " across the loop point" : "", checked, worst_shift * 1000.0 / PcmFeed::RATE, worst, empty);
    check(checked > 10 && worst > 0.95 && std::abs(worst_shift) < 350 && empty < frames / 5, what);
}

static std::string written(const char *text) {
    std::ofstream("sync_test.txt", std::ios::trunc) << text;
    SyncSettings sync("sync_test.txt");
    sync.load();
    return std::string(sync.outputName()) + " " + sync.text();
}

int main(int, char **argv) {
    std::ifstream in(argv[1], std::ios::binary);
    std::vector<char> b((std::istreambuf_iterator<char>(in)), {});
    wav.resize((b.size() - 44) / 2);
    memcpy(wav.data(), b.data() + 44, wav.size() * 2);

    std::remove("sync_test.txt");
    SyncSettings sync("sync_test.txt");
    sync.load();
    check(sync.text() == "0 ms", "no file: TV starts at 0");
    sync.nextOutput();
    check(sync.delay() == 200, "Bluetooth starts at 200");
    sync.change(30);
    check(sync.save(), "saves");
    SyncSettings again("sync_test.txt");
    again.load();
    check(again.delay() == 230 && !strcmp(again.outputName(), "Bluetooth"), "comes back as saved");
    again.nextOutput();
    check(again.delay() == 0, "TV keeps its own value");
    check(again.save() && again.save(), "saves over an existing file");
    for (int i = 0; i < 100; i++) sync.change(50);
    check(sync.delay() == SyncSettings::HIGHEST, "stops at the top");
    for (int i = 0; i < 100; i++) sync.change(-50);
    check(sync.delay() == SyncSettings::LOWEST, "stops at the bottom");
    sync.reset();
    check(sync.delay() == 200, "reset");
    check(written("output=1\nbluetooth=99999\n") == "Bluetooth +600 ms", "too large a value is limited");
    check(written("output=7\ntv=abc\n\n=\nrubbish") == "TV or wired speaker 0 ms", "damaged file is ignored");
    check(written("output=1\r\nbluetooth=-40\r\n") == "Bluetooth -40 ms", "Windows line ends");
    check(std::fabs(sync.heardPosition(10, 60, false) - 9.84) < 1e-9, "200 ms: visuals run 160 ms behind the player");
    check(std::fabs(sync.heardPosition(0.05, 60, true) - 59.89) < 1e-9, "just after the loop: still the old end");

    for (int delay: {0, 200, 600, -200}) play(argv[2], delay, false, 0, 5);
    play(argv[2], 250, true, wav.size() / 2.0 / PcmFeed::RATE - 2, 5);
    printf(bad ? "%d FAILED\n" : "ALL PASSED\n", bad);
    return bad;
}
