#ifndef SPIN_MPV_AUDIO_H
#define SPIN_MPV_AUDIO_H

#include <cstdint>
#include <string>
#include <mpv/client.h>

class MpvAudio {
public:
    explicit MpvAudio(const std::string &configPath);

    ~MpvAudio();

    bool isAvailable() const { return handle != nullptr; }

    int64_t load(const std::string &file, bool loop, double start = 0);

    int pause();

    int resume();

    int stop();

    void setVolume(int percent);

    void setAudioFilter(const std::string &filter);

    bool isPaused();

    bool isPlaying();

    double getPosition();

    double getDuration();

    std::string getText(const char *property);

    mpv_event *poll();

private:
    mpv_handle *handle = nullptr;
};

#endif
