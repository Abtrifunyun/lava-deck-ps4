#include "../../../src/home_player.h"
#include "shell_companion.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

bool stageAway = false;

static const char *FOLDER = "/data/ShellCompanion/ps4";
static std::string state = "stopped";
static std::vector<std::string> files;
static int track = 0;
static double position = 0;
static std::chrono::steady_clock::time_point since;

static double shellSong() { return getenv("STAGE_SHELL_SONG") ? atof(getenv("STAGE_SHELL_SONG")) : 1e9; }

static void advance() {
    const auto now = std::chrono::steady_clock::now();
    if (state == "playing") {
        position += std::chrono::duration<double>(now - since).count();
        while (position > shellSong() && !files.empty()) {
            position -= shellSong();
            track = (track + 1) % (int) files.size();
        }
    }
    since = now;
}

static void readQueue() {
    std::ifstream in(std::string(FOLDER) + "/queue.txt");
    files.clear();
    track = 0;
    position = 0;
    for (std::string line; std::getline(in, line);) {
        if (line.rfind("#start ", 0) == 0) track = atoi(line.c_str() + 7);
        else if (line.rfind("#position ", 0) == 0) position = atoi(line.c_str() + 10) / 1000.0;
        else if (!line.empty()) files.push_back(line.substr(0, line.find('\t')));
    }
}

bool isInBackground() { return stageAway; }

const char *packageId() { return "LAVA00000"; }

void showNotice(const char *text) { printf("NOTICE %s\n", text); }

extern "C" {

int scInit(const char *, const char *) { return 0; }

int scPlayerRunning(void) { return getenv("STAGE_SHELL_PLAYING") != nullptr; }

int scOpen(char *what, size_t size) {
    snprintf(what, size, "pretend shell");
    if (getenv("STAGE_SHELL_PLAYING")) {
        readQueue();
        state = "playing";
        since = std::chrono::steady_clock::now();
    }
    return getenv("STAGE_NO_SHELL") ? -1 : 0;
}

int scWriteQueue(const ScQueue *queue, const ScTrack *tracks, uint32_t count) {
    std::ofstream out(std::string(FOLDER) + "/queue.txt", std::ios::trunc);
    out << "#start " << queue->index << "\n#position " << queue->positionMs << "\n";
    for (uint32_t i = 0; i < count; i++) {
        const std::string path = tracks[i].local;
        out << (path.rfind("/data/", 0) == 0 ? "/user" : "") << path << "\t" << tracks[i].title << "\t" << tracks[i].artist
            << "\t" << tracks[i].album << "\n";
    }
    return out.flush() ? 0 : -1;
}

int scCommand(const char *command) {
    advance();
    std::string text = command;
    for (char &c: text) if (c == '\n') c = ' ';
    printf("SHELL told: %s\n", text.c_str());
    if (strstr(command, "reload")) readQueue();
    if (strstr(command, "play")) state = "playing";
    if (strstr(command, "stop")) state = "stopped";
    return 0;
}

int scMusicTakeBack(void) {
    advance();
    state = "stopped";
    return 0;
}

int scReadQueueStatus(ScQueueStatus *out) {
    advance();
    memset(out, 0, sizeof(*out));
    snprintf(out->state, sizeof(out->state), "%s", state.c_str());
    out->track = out->index = track;
    out->count = (int) files.size();
    out->positionMs = (uint32_t) (position * 1000);
    return 0;
}

}
