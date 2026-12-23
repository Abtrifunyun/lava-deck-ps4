#include "../../../src/mpv_audio.h"
#include "../../../src/sound_out.h"
#include "stage.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>

namespace {
    struct Sent {
        mpv_event_id id;
        int reason;
        double at;
        int64_t entry;
    };

    std::deque<Sent> events;
    std::string file;
    bool playing = false, paused = false, looping = false;
    double started = 0, pausedAt = 0, length = 0;
    mpv_event sent;
    mpv_event_end_file ended;
    mpv_event_start_file begun;
    int64_t entry = 0;

    bool has(const char *word) { return file.find(word) != std::string::npos; }

    bool stuck() { return has("spin-sync") && getenv("STAGE_STUCK"); }

    double raw() { return (paused ? pausedAt : stageNow()) - started; }
}

extern "C" const char *mpv_error_string(int error) { return error ? "unrecognized file format" : "success"; }

MpvAudio::MpvAudio(const std::string &) { handle = (mpv_handle *) &sent; }

MpvAudio::~MpvAudio() = default;

int64_t MpvAudio::load(const std::string &path, bool loop, double start) {
    printf("MpvAudio::load(%s)\n", path.c_str());
    const double now = stageNow();
    for (auto it = events.begin(); it != events.end();) {
        it = it->at > now ? events.erase(it) : it + 1;
    }
    if (playing) {
        events.push_back({MPV_EVENT_END_FILE, MPV_END_FILE_REASON_STOP, 0, entry});
    }
    entry++;
    file = path;
    looping = loop;
    length = has("spin-demo") ? 62.95 : has("spin-sync") ? 240 : 201;
    started = now + 0.15 - start;
    pausedAt = now;
    playing = true;
    events.push_back({MPV_EVENT_START_FILE, 0, 0, entry});
    if (has("bad")) {
        events.push_back({MPV_EVENT_END_FILE, MPV_END_FILE_REASON_ERROR, now + 0.1, entry});
    } else {
        events.push_back({MPV_EVENT_FILE_LOADED, 0, now + 0.1, entry});
        if (has("broken")) {
            events.push_back({MPV_EVENT_END_FILE, MPV_END_FILE_REASON_EOF, now + 0.1, entry});
        }
    }
    return getenv("STAGE_NO_IDS") ? -1 : entry;
}

int MpvAudio::pause() {
    if (!paused) pausedAt = stageNow();
    paused = true;
    return 0;
}

int MpvAudio::resume() {
    if (paused) started += stageNow() - pausedAt;
    paused = false;
    return 0;
}

static float stageGain = 1;
void SoundOut::set(int eq, bool leveling) { printf("SoundOut::set(%d, %d)\n", eq, leveling); }
void SoundOut::setVolume(int) {}
float SoundOut::getGain() { return stageGain; }
void SoundOut::setGain(float gain) { stageGain = gain; }
int MpvAudio::stop() {
    if (playing) events.push_back({MPV_EVENT_END_FILE, MPV_END_FILE_REASON_STOP, 0, entry});
    playing = false;
    return 0;
}

bool MpvAudio::isPaused() { return paused; }

bool MpvAudio::isPlaying() { return playing; }

double MpvAudio::getPosition() {
    if (!playing || stuck()) return 0;
    double position = std::fmax(0, raw());
    if (looping) position = std::fmod(position, length);
    return std::floor(position / 0.0427) * 0.0427 + 0.0213;
}

double MpvAudio::getDuration() { return playing ? length : 0; }

std::string MpvAudio::getText(const char *property) {
    if (!strcmp(property, "audio-codec-name")) return "flac";
    if (!strcmp(property, "current-ao")) return "sdl";
    if (has("Tagged")) {
        if (!strcmp(property, "metadata/by-key/title")) return "D\xc3\xa9j\xc3\xa0 Vu (Live in K\xc3\xb6ln)";
        if (!strcmp(property, "metadata/by-key/artist")) return "Beyonc\xc3\xa9";
        if (!strcmp(property, "metadata/by-key/album")) return "Stage Album";
    }
    return "";
}

mpv_event *MpvAudio::poll() {
    memset(&sent, 0, sizeof sent);
    if (!events.empty() && events.front().at <= stageNow()) {
        ended = {};
        ended.reason = events.front().reason;
        ended.error = ended.reason == MPV_END_FILE_REASON_ERROR ? -1 : 0;
        ended.playlist_entry_id = events.front().entry;
        begun.playlist_entry_id = events.front().entry;
        sent.event_id = events.front().id;
        sent.data = sent.event_id == MPV_EVENT_START_FILE ? (void *) &begun : (void *) &ended;
        events.pop_front();
    }
    return &sent;
}
