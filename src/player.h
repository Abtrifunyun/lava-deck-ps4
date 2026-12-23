#ifndef SPIN_PLAYER_H
#define SPIN_PLAYER_H

#include <cstdint>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

#include "cover_search.h"
#include "covers.h"
#include "favorite_songs.h"
#include "music_pulse.h"
#include "pcm_feed.h"
#include "sync_settings.h"
#include "track_finder.h"

class Milkdrop;

class MpvAudio;

struct mpv_event_end_file;

class Player {
public:
    struct Song {
        std::string path;
        std::string title;
        std::string info;
        std::string artist;
        std::string album;
        int track = 0;
        int disc = 0;
        int year = 0;
        double seconds = 0;
        long long added = 0;
        int artistAt = -1;
        int albumAt = -1;
        int anyAlbumAt = -1;
        int folderAt = -1;
    };

    struct Album {
        std::string name;
        std::string artist;
        int year = 0;
        double seconds = 0;
        std::vector<int> songs;
        long long added = 0;
        std::string key;
    };

    struct Artist {
        std::string name;
        int songs = 0;
        std::vector<Album> albums;
        long long added = 0;
    };

    struct Folder {
        std::string name;
        std::string path;
        std::vector<int> songs;
        long long added = 0;
    };

    static constexpr double BEEP_SPACING = 1.2;
    static constexpr double BEEP_LENGTH = 0.11;

    Player(const std::string &appFolder, const std::string &saveFolder);

    ~Player();

    struct Place {
        std::vector<Song> songs;
        int at = -1;
        double seconds = 0;
        bool paused = false;
    };

    void start(const Place &place);

    void stop();

    Place getPlace() const;

    void goOn(int orderAt, double seconds, bool pausedThere);

    void hold();

    void update(double now, Milkdrop &milkdrop);

    void playSong(int index);

    void playFiles(const std::vector<Song> &list, int index);

    void playSongs(const std::vector<int> &indexes, int position);

    void step(int by);

    void back();

    void setShuffled(bool on);

    bool isShuffled() const { return shuffled; }

    bool toggleFavorite(const std::string &path);

    void reloadFavorites();

    const FavoriteSongs &getFavorites() const { return favorites; }

    bool isFavoritePlaying() const { return !playingPath.empty() && favorites.has(playingPath); }

    void togglePause();

    void setVolume(int percent);

    int getVolume() const { return volume; }

    void setAudio(int eqPreset, bool leveling);

    int getEq() const { return eq; }

    bool isLeveling() const { return leveling; }

    void findMusic();

    bool isFinding() const { return finding; }

    const std::vector<Song> &getSongs() const { return library; }

    const std::vector<Artist> &getArtists() const { return artists; }

    const std::vector<Album> &getAlbums() const { return albums; }

    const std::vector<Folder> &getFolders() const { return folders; }

    int findSong(const std::string &path) const;

    CoverRequest songCover(int index) const;

    CoverRequest albumCover(int index) const;

    CoverRequest folderCover(int index) const;

    CoverRequest playingCover() const;

    std::string savedCover(const std::string &albumKey) const;

    std::vector<CoverSearch::Album> albumsForSearch() const;

    bool isReadingDetails() const { return detailsPending; }

    int detailsDone() const { return finder.tagsDone(); }

    int getCurrent() const { return libraryAt; }

    const std::string &getPlayingPath() const { return playingPath; }

    unsigned int getListVersion() const { return listVersion; }

    unsigned int getLibraryVersion() const { return libraryVersion; }

    unsigned int getSongVersion() const { return songVersion; }

    const std::string &getTitle() const { return title; }

    MusicPulse &getPulse() { return pulse; }

    const std::string &getArtist() const { return artist; }

    bool isPaused() const { return paused; }

    double getPosition() const { return position; }

    double getDuration() const { return duration; }

    size_t takeFed();

    void startTest();

    void stopTest();

    bool isTesting() const { return testing; }

    bool isTestStuck() const { return testing && testFailed; }

    int getBeeps() const { return beeps; }

    double sinceBeep() const;

    SyncSettings sync;

private:
    void playDemo(double start = 0);

    void startQueued(int index, double start = 0);

    void pick(int index);

    void deal(int first);

    void load(const std::string &path, bool loop, double start);

    void loadTest();

    void watchTest(double now);

    void takeTracks();

    void takeDetails();

    void handleEvents();

    void onEnd(const mpv_event_end_file *end);

    void readTags();

    std::string demoFile, testFile, demoCover, coverFolder;
    MpvAudio *audio = nullptr;
    PcmFeed feed;
    MusicPulse pulse;
    SmoothClock smooth;
    TrackFinder finder;
    FavoriteSongs favorites;
    std::vector<Song> library, queue;
    std::vector<int> mix;
    std::mt19937 chance;
    std::vector<Artist> artists;
    std::vector<Album> albums;
    std::vector<Folder> folders;
    std::unordered_map<std::string, int> byPath;
    std::vector<int16_t> samples;
    std::string title, artist, playingPath;
    int queueAt = -1, libraryAt = -1, mixAt = -1;
    int64_t entry = -1, startedEntry = -1;
    int failures = 0;
    unsigned int listVersion = 0, songVersion = 0, libraryVersion = 0;
    bool loaded = false, paused = false, finding = false, looping = false;
    bool pauseWhenLoaded = false, resumePaused = false;
    bool testing = false, testFailed = false, queueIsLibrary = true, detailsPending = false, shuffled = false;
    int volume = 100;
    int eq = 0;
    bool leveling = false;
    int testTries = 0, beeps = 0, lastBeep = 0;
    double position = 0, duration = 0, heard = 0, reached = 0, resumeAt = 0;
    double testMoved = 0, testLast = 0, testLogged = 0;
    size_t fed = 0;
};

#endif
