#include "sound_out.h"

#include <SDL2/SDL.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>

extern "C" {
#include "dsp.h"
}

static std::atomic<int> eqWanted{0}, volumeWanted{0};
static std::atomic<bool> levelingWanted{false};
static std::atomic<float> gainWanted{0}, gainNow{1};
static SDL_AudioCallback source = nullptr;
static void *sourceData = nullptr;
static SDL_AudioSpec format;

template<typename T>
static void process(T *samples, int frames, void (*stereo)(T *, int)) {
    if (format.channels == 2) {
        stereo(samples, frames);
        return;
    }
    T both[512];
    for (int at = 0; at < frames; at += 256) {
        const int count = std::min(256, frames - at);
        for (int i = 0; i < count; i++) {
            both[2 * i] = both[2 * i + 1] = samples[at + i];
        }
        stereo(both, count);
        for (int i = 0; i < count; i++) {
            samples[at + i] = both[2 * i];
        }
    }
}

static void fill(void *, Uint8 *data, int size) {
    source(sourceData, data, size);
    dspSet(eqWanted, levelingWanted);
    dspVolume((float) std::pow(volumeWanted / 100.0, 3));
    const float gain = gainWanted.exchange(0);
    if (gain > 0) {
        dspGainSet(gain);
    }
    if (format.format == AUDIO_F32SYS) {
        process((float *) data, size / (int) sizeof(float) / format.channels, dspProcessFloat);
    } else {
        process((int16_t *) data, size / (int) sizeof(int16_t) / format.channels, dspProcess);
    }
    gainNow = dspGain();
}

extern "C" int __real_SDL_OpenAudio(SDL_AudioSpec *desired, SDL_AudioSpec *obtained);

extern "C" int __wrap_SDL_OpenAudio(SDL_AudioSpec *desired, SDL_AudioSpec *obtained) {
    source = desired->callback;
    sourceData = desired->userdata;
    desired->callback = fill;
    const int result = obtained ? __real_SDL_OpenAudio(desired, obtained) : -1;
    desired->callback = source;
    if (result != 0) {
        return result;
    }
    format = *obtained;
    const bool known = (format.format == AUDIO_F32SYS || format.format == AUDIO_S16SYS) &&
                       (format.channels == 1 || format.channels == 2);
    printf("SoundOut: %d Hz, %d channels, format %x%s\n", format.freq, format.channels, format.format,
           known ? "" : ": not supported");
    if (!known) {
        SDL_CloseAudio();
        return -1;
    }
    return 0;
}

void SoundOut::set(int eq, bool leveling) {
    eqWanted = eq;
    levelingWanted = leveling;
}

void SoundOut::setVolume(int percent) {
    volumeWanted = std::max(0, std::min(100, percent));
}

float SoundOut::getGain() {
    return gainNow;
}

void SoundOut::setGain(float gain) {
    gainWanted = gain;
    gainNow = gain;
}
