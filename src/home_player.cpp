#include "home_player.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sys/stat.h>
#include <unistd.h>

#include "shell_companion.h"
#include "sc_build.h"

static const char *SHELL_DATA = "/user/data/";
static const int CHECK_FRAMES = 6;

bool HomePlayer::open() {
    if (tried) {
        return ready;
    }
    tried = true;
    mkdir(folder.substr(0, folder.rfind('/')).c_str(), 0777);
    mkdir(folder.c_str(), 0777);
    const std::string off = folder + "/mcw.off", fake = folder + "/mcw-fake.txt", verbose = folder + "/mcw-verbose";
    if (menu == Off) {
        std::ofstream(off, std::ios::trunc) << "\n";
    } else {
        std::remove(off.c_str());
        if (menu == Observe) {
            std::ofstream(fake, std::ios::trunc) << "off\n";
            std::ofstream(verbose, std::ios::trunc) << "\n";
        } else {  // On: controls live, shown as Lava Deck (our title), not Spotify
            std::ofstream(fake, std::ios::trunc) << packageId() << "\n";
            std::ofstream(verbose, std::ios::trunc) << "\n";
        }
    }
    char what[256] = "";
    scInit(packageId(), "Lava Deck");
#ifdef LAVA_TEST
    // Test builds reload: unload any old module (GoldHEN PROCESS_PRX_UNLOAD) and
    // load this build fresh, so a new plugin takes effect without a PS4 restart.
    const int result = scReload(what, sizeof(what));
#else
    const int result = scOpen(what, sizeof(what));
#endif
    ready = result == 0;
    printf("HomePlayer: %s (%s)\n", ready ? "ready" : "not available", what);
    if (ready) {
        std::ifstream in(folder + "/module.txt");
        std::string stamp;
        std::getline(in, stamp);
        while (!stamp.empty() && (stamp.back() == '\r' || stamp.back() == '\n')) {
            stamp.pop_back();
        }
        if (!stamp.empty() && stamp != SC_BUILD_STAMP) {
            staleModule = true;
            printf("HomePlayer: an older background player (build %s, not %s) is still loaded; restart the PS4 "
                   "for the new one\n", stamp.c_str(), SC_BUILD_STAMP);
        }
    }
    return ready;
}

void HomePlayer::checkReload() {
#ifdef LAVA_TEST
    const std::string trig = folder + "/reload-now";
    if (access(trig.c_str(), F_OK) != 0) {
        return;
    }
    std::remove(trig.c_str());
    char what[256] = "";
    const int rc = scReload(what, sizeof(what));
    printf("HomePlayer: live reload %s (%s)\n", rc == 0 ? "ok" : "failed", what);
#endif
}

void HomePlayer::writeAudio(int eq, bool leveling) const {
    mkdir(folder.substr(0, folder.rfind('/')).c_str(), 0777);
    mkdir(folder.c_str(), 0777);
    const std::string part = folder + "/audio.txt.part";
    {
        std::ofstream out(part, std::ios::trunc);
        out << "eq=" << eq << "\n" << "leveling=" << (leveling ? 1 : 0) << "\n";
    }
    std::rename(part.c_str(), (folder + "/audio.txt").c_str());
}

Player::Place HomePlayer::start(bool) {
    // Adopt a background session on launch whatever the Keep-playing setting
    // or the full handshake: if the plugin is playing we must take it over, or
    // the app would start a second stream over it (a reopen played the old
    // queue under the new session). "Keep playing" only gates handing OVER
    // later (update), not taking back now.
    open();
    ScQueueStatus status{};
    if (scReadQueueStatus(&status) != 0 || strcmp(status.state, "stopped") == 0) {
        return {};
    }
    const bool paused = strcmp(status.state, "paused") == 0;
    if (scMusicTakeBack() != 0) {
        printf("HomePlayer: the music did not come back\n");
    }
    scReadQueueStatus(&status);
    Player::Place place = readQueue();
    place.at = status.track;
    place.seconds = status.positionMs / 1000.0;
    place.paused = paused;
    printf("HomePlayer: going on with song %d of %zu at %.1f s\n", place.at + 1, place.songs.size(), place.seconds);
    return place;
}

Player::Place HomePlayer::readQueue() const {
    Player::Place place;
    std::ifstream in(folder + "/queue.txt");
    for (std::string line; std::getline(in, line);) {
        if (line.empty() || line[0] != '/') {
            continue;
        }
        std::string fields[4];
        size_t at = 0;
        for (std::string &field: fields) {
            const size_t tab = line.find('\t', at);
            field = line.substr(at, tab == std::string::npos ? std::string::npos : tab - at);
            if (tab == std::string::npos) {
                break;
            }
            at = tab + 1;
        }
        Player::Song song;
        song.path = fields[0].rfind(SHELL_DATA, 0) == 0 ? fields[0].substr(5) : fields[0];
        song.title = fields[1].empty() ? TrackFinder::titleFromPath(song.path) : fields[1];
        song.info = TrackFinder::infoFromPath(song.path);
        song.artist = fields[2];
        song.album = fields[3];
        place.songs.push_back(song);
    }
    return place;
}

bool HomePlayer::handOver(Player &player) {
    const Player::Place place = player.getPlace();
    if (place.at < 0 || place.paused || player.isTesting()) {
        return false;
    }
    const int most = 10000, count = (int) place.songs.size();
    const int first = count > most ? std::max(0, std::min(place.at - most / 10, count - most)) : 0;
    std::vector<ScTrack> tracks;
    tracks.reserve((size_t) std::min(count, most));
    for (int i = first; i < count && i < first + most; i++) {
        const Player::Song &song = place.songs[(size_t) i];
        ScTrack track{};
        track.local = song.path.c_str();
        track.title = song.title.empty() ? "Unknown song" : song.title.c_str();
        track.artist = song.artist.empty() ? "Unknown artist" : song.artist.c_str();
        track.album = song.album.empty() ? "Unknown album" : song.album.c_str();
        tracks.push_back(track);
    }
    ScQueue queue{};
    queue.index = (uint32_t) (place.at - first);
    queue.positionMs = (uint32_t) (std::max(0.0, place.seconds) * 1000);
    char command[96];
    snprintf(command, sizeof(command), "volume=%d\nrepeat=1\nshuffle=0\nreload\nplay\n",
             (int) (32768 * std::pow(player.getVolume() / 100.0, 3)));
    player.hold();
    if (scWriteQueue(&queue, tracks.data(), (uint32_t) tracks.size()) != 0 || scCommand(command) != 0) {
        printf("HomePlayer: could not hand the music over\n");
        player.togglePause();
        return false;
    }
    offset = first;
    printf("HomePlayer: handed over %zu songs, \"%s\" at %.1f s\n", tracks.size(),
           place.songs[(size_t) place.at].title.c_str(), place.seconds);
    return true;
}

void HomePlayer::takeBack(Player &player) {
    ScQueueStatus status{};
    const bool paused = scReadQueueStatus(&status) == 0 && strcmp(status.state, "paused") == 0;
    const int result = scMusicTakeBack();
    if (scReadQueueStatus(&status) != 0) {
        printf("HomePlayer: nothing heard from the home screen\n");
        player.togglePause();
        return;
    }
    printf("HomePlayer: took the music back (%d), song %d at %.1f s\n", result, status.track + 1, status.positionMs / 1000.0);
    player.goOn(status.track + offset, status.positionMs / 1000.0, paused);
}

void HomePlayer::update(Player &player, bool wanted) {
    if (++frames < CHECK_FRAMES) {
        return;
    }
    frames = 0;
    const bool gone = isInBackground();
    if (gone != away) {
        away = gone;
        printf("HomePlayer: %s\n", away ? "the app is in the background" : "the app is back");
        if (away && wanted && open()) {
            handed = handOver(player);
        } else if (!away && handed) {
            handed = false;
            takeBack(player);
        }
    }
}

void HomePlayer::stop() {
    // Keep playing when the app goes (model A): a session handed to the plugin
    // (backgrounded, a game started) plays on, to be stopped from the quick
    // menu or taken back when the app reopens. A foreground exit stops on its
    // own, because the app's own player ends with it and nothing was handed.
    handed = false;
}
