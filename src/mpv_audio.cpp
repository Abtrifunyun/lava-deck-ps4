#include <cstdio>
#include "mpv_audio.h"

MpvAudio::MpvAudio(const std::string &configPath) {
    handle = mpv_create();
    if (!handle) {
        printf("MpvAudio: mpv_create failed\n");
        return;
    }

    mpv_set_option_string(handle, "vid", "no");
    mpv_set_option_string(handle, "vo", "null");
    mpv_set_option_string(handle, "sid", "no");
    mpv_set_option_string(handle, "audio-channels", "stereo");
    mpv_set_option_string(handle, "idle", "yes");
    mpv_set_option_string(handle, "ignore-path-in-watch-later-config", "yes");
    if (!configPath.empty()) {
        mpv_set_option_string(handle, "config", "yes");
        mpv_set_option_string(handle, "config-dir", configPath.c_str());
    }

    int res = mpv_initialize(handle);
    if (res) {
        printf("MpvAudio: mpv_initialize failed: %s\n", mpv_error_string(res));
        mpv_terminate_destroy(handle);
        handle = nullptr;
        return;
    }

    mpv_request_log_messages(handle, "warn");
}

MpvAudio::~MpvAudio() {
    if (handle) {
        mpv_terminate_destroy(handle);
    }
}

int64_t MpvAudio::load(const std::string &file, bool loop, double start) {
    if (!handle) {
        return -1;
    }
    printf("MpvAudio::load(%s)\n", file.c_str());
    mpv_set_property_string(handle, "loop-file", loop ? "inf" : "no");
    char options[48] = "";
    if (start > 0.5) {
        snprintf(options, sizeof(options), "start=%d.%03d", (int) start, (int) (start * 1000) % 1000);
    }
    const char *cmd[] = {"loadfile", file.c_str(), "replace", options, nullptr};
    if (mpv_command(handle, cmd) < 0) {
        return -1;
    }
    int64_t entry = -1;
    mpv_get_property(handle, "playlist/0/id", MPV_FORMAT_INT64, &entry);
    return entry;
}

int MpvAudio::pause() {
    return handle ? mpv_set_property_string(handle, "pause", "yes") : -1;
}

int MpvAudio::resume() {
    return handle ? mpv_set_property_string(handle, "pause", "no") : -1;
}

int MpvAudio::stop() {
    return handle ? mpv_command_string(handle, "stop") : -1;
}

void MpvAudio::setVolume(int percent) {
    if (handle) {
        double volume = percent;
        mpv_set_property(handle, "volume", MPV_FORMAT_DOUBLE, &volume);
    }
}

void MpvAudio::setAudioFilter(const std::string &filter) {
    if (handle) {
        mpv_set_property_string(handle, "af", filter.c_str());
    }
}

bool MpvAudio::isPaused() {
    int flag = 0;
    if (handle) {
        mpv_get_property(handle, "pause", MPV_FORMAT_FLAG, &flag);
    }
    return flag == 1;
}

bool MpvAudio::isPlaying() {
    int idle = 1;
    if (handle) {
        mpv_get_property(handle, "idle-active", MPV_FORMAT_FLAG, &idle);
    }
    return idle == 0;
}

double MpvAudio::getPosition() {
    double position = 0;
    if (handle) {
        mpv_get_property(handle, "time-pos", MPV_FORMAT_DOUBLE, &position);
    }
    return position;
}

double MpvAudio::getDuration() {
    double duration = 0;
    if (handle) {
        mpv_get_property(handle, "duration", MPV_FORMAT_DOUBLE, &duration);
    }
    return duration;
}

std::string MpvAudio::getText(const char *property) {
    std::string text;
    if (handle) {
        char *value = mpv_get_property_string(handle, property);
        if (value) {
            text = value;
            mpv_free(value);
        }
    }
    return text;
}

mpv_event *MpvAudio::poll() {
    return handle ? mpv_wait_event(handle, 0) : nullptr;
}
