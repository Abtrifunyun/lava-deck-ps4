#ifndef SPIN_SOUND_OUT_H
#define SPIN_SOUND_OUT_H

class SoundOut {
public:
    static void set(int eq, bool leveling);

    static void setVolume(int percent);

    static float getGain();

    static void setGain(float gain);
};

#endif
