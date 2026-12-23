#ifndef SPIN_MUSIC_PULSE_H
#define SPIN_MUSIC_PULSE_H

#include <cstddef>
#include <cstdint>

class MusicPulse {
public:
    void add(const int16_t *stereo, size_t frames, double now);

    void update(double now);

    float level() const { return bass; }

    float kick() const { return punch; }

    int takeKicks();

private:
    float low = 0, lower = 0, envelope = 0, average = 0, bass = 0, punch = 0, wanted = 0;
    double lastKick = -10, lastUpdate = -1, lastSound = -10;
    int kicks = 0;
};

#endif
