#include "music_pulse.h"

#include <algorithm>
#include <cmath>

static const float RATE = 44100.0f;
static const float CUTOFF = 150.0f;
static const float ATTACK = 0.02f;
static const float RELEASE = 0.25f;
static const float SETTLE = 3.0f;
static const float KICK_RATIO = 1.35f;
static const double KICK_GAP = 0.22;
static const float KICK_RISE = 0.09f;
static const float KICK_FALL = 0.3f;
static const float QUIET = 0.002f;

void MusicPulse::add(const int16_t *stereo, size_t frames, double now) {
    if (frames == 0) {
        return;
    }
    const float pole = 1.0f - std::exp(-2.0f * 3.14159265f * CUTOFF / RATE);
    double energy = 0;
    for (size_t i = 0; i < frames; i++) {
        const float mono = ((float) stereo[i * 2] + (float) stereo[i * 2 + 1]) / 65536.0f;
        low += pole * (mono - low);
        lower += pole * (low - lower);
        energy += (double) lower * lower;
    }
    const float loud = (float) std::sqrt(energy / (double) frames);
    const float seconds = (float) frames / RATE;
    const float rising = loud > envelope ? ATTACK : RELEASE;
    envelope += (loud - envelope) * (1.0f - std::exp(-seconds / rising));
    average += (envelope - average) * (1.0f - std::exp(-seconds / SETTLE));
    if (average > QUIET) {
        lastSound = now;
        const float ratio = envelope / average;
        bass = std::clamp((ratio - 0.5f) / 1.3f, 0.0f, 1.0f);
        if (ratio > KICK_RATIO && loud >= envelope * 0.98f && now - lastKick > KICK_GAP) {
            lastKick = now;
            wanted = std::max(wanted, std::clamp((ratio - 1.0f) * 1.2f, 0.35f, 1.0f));
            kicks++;
        }
    }
}

void MusicPulse::update(double now) {
    const float step = lastUpdate < 0 ? 0.0f : (float) std::min(0.1, now - lastUpdate);
    lastUpdate = now;
    if (now - lastSound > 0.3) {
        bass *= std::exp(-step / 0.3f);
    }
    if (wanted > punch) {
        punch += (wanted - punch) * (1.0f - std::exp(-step / KICK_RISE));
        if (wanted - punch < 0.02f) {
            wanted = 0;
        }
    } else {
        wanted = 0;
        punch *= std::exp(-step / KICK_FALL);
    }
}

int MusicPulse::takeKicks() {
    const int count = kicks;
    kicks = 0;
    return count;
}
