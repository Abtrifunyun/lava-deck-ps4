#include "sync_settings.h"
#include "save_file.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>

static const char *NAMES[SyncSettings::OUTPUTS] = {"TV or wired speaker", "Bluetooth"};
static const char *KEYS[SyncSettings::OUTPUTS] = {"tv", "bluetooth"};
static const int DEFAULTS[SyncSettings::OUTPUTS] = {0, 200};
static const double PICTURE_DELAY = 0.040;

static int limited(int value) {
    return std::min(SyncSettings::HIGHEST + 0, std::max(SyncSettings::LOWEST + 0, value));
}

SyncSettings::SyncSettings(const std::string &file) : path(file) {
    for (int i = 0; i < OUTPUTS; i++) {
        delays[i] = DEFAULTS[i];
    }
}

void SyncSettings::load() {
    std::ifstream in(path);
    for (std::string line; std::getline(in, line);) {
        const auto equals = line.find('=');
        if (equals == std::string::npos) {
            continue;
        }
        const std::string key = line.substr(0, equals);
        const char *start = line.c_str() + equals + 1;
        char *end = nullptr;
        const long value = strtol(start, &end, 10);
        if (end == start) {
            continue;
        }
        if (key == "output" && value >= 0 && value < OUTPUTS) {
            output = (int) value;
        }
        for (int i = 0; i < OUTPUTS; i++) {
            if (key == KEYS[i] && value >= -100000 && value <= 100000) {
                delays[i] = limited((int) value);
            }
        }
    }
}

bool SyncSettings::save() const {
    const std::string part = path + ".part";
    {
        std::ofstream out(part, std::ios::trunc);
        out << "output=" << output << "\n";
        for (int i = 0; i < OUTPUTS; i++) {
            out << KEYS[i] << "=" << delays[i] << "\n";
        }
        if (!out.flush()) {
            return false;
        }
    }
    return replaceFile(part, path);
}

void SyncSettings::nextOutput() {
    output = (output + 1) % OUTPUTS;
}

void SyncSettings::change(int milliseconds) {
    delays[output] = limited(delays[output] + milliseconds);
}

void SyncSettings::reset() {
    delays[output] = DEFAULTS[output];
}

const char *SyncSettings::outputName() const {
    return NAMES[output];
}

std::string SyncSettings::text() const {
    char value[32];
    snprintf(value, sizeof(value), "%+d ms", delays[output]);
    return delays[output] == 0 ? "0 ms" : value;
}

double SyncSettings::heardPosition(double position, double duration, bool looping) const {
    double heard = position + PICTURE_DELAY - delays[output] / 1000.0;
    if (looping && duration > 1) {
        if (heard < 0) {
            heard += duration;
        } else if (heard >= duration) {
            heard -= duration;
        }
    }
    return heard;
}
