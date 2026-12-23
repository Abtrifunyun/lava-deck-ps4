#include "player.h"
#include "eq_presets.h"
#include "sound_out.h"
#include "milkdrop.h"
#include "mpv_audio.h"
#include "ps4_kit.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <map>
#include <numeric>

static const int MAX_FAILURES = 8;
static const int MAX_TEST_TRIES = 3;
static const int TEST_VOLUME = 50;

Player::Player(const std::string &appFolder, const std::string &saveFolder)
        : sync(saveFolder + "/sync.txt"), demoFile(appFolder + "spin-demo.flac"), testFile(appFolder + "spin-sync.flac"),
          demoCover(appFolder + "skin/app.png"), coverFolder(saveFolder + "/covers/"),
          favorites(saveFolder + "/favorite-songs.txt") {
    finder.setCacheFile(saveFolder + "/library.tsv");
    sync.load();
    favorites.load();
    const auto seed = std::chrono::system_clock::now().time_since_epoch().count();
    chance.seed((unsigned) (seed ^ (seed >> 32)));
    printf("Player: sync %s, %s, %d favorite songs\n", sync.outputName(), sync.text().c_str(), favorites.count());
    ps4_kit_set_new_thread_priority(620);
    audio = new MpvAudio("");
    ps4_kit_set_new_thread_priority(0);
    if (!audio->isAvailable()) {
        printf("Player: no audio player\n");
    }
}

Player::~Player() {
    delete audio;
}

void Player::start(const Place &place) {
    if (place.at >= 0 && place.at < (int) place.songs.size()) {
        queue = place.songs;
        queueIsLibrary = false;
        if (shuffled) {
            deal(place.at);
        }
        startQueued(place.at, place.seconds);
        pauseWhenLoaded = place.paused;
    } else {
        playDemo();
    }
    findMusic();
}

Player::Place Player::getPlace() const {
    Place place;
    if (queueAt < 0 || playingPath.empty()) {
        return place;
    }
    if (shuffled && mixAt >= 0 && mix.size() == queue.size() && mix[(size_t) mixAt] == queueAt) {
        place.songs.reserve(mix.size());
        for (int index: mix) {
            place.songs.push_back(queue[(size_t) index]);
        }
        place.at = mixAt;
    } else {
        place.songs = queue;
        place.at = queueAt;
    }
    place.seconds = position;
    place.paused = paused;
    return place;
}

void Player::goOn(int orderAt, double seconds, bool pausedThere) {
    if (orderAt < 0 || orderAt >= (int) queue.size()) {
        return;
    }
    const bool mixed = shuffled && mix.size() == queue.size();
    if (mixed) {
        mixAt = orderAt;
    }
    startQueued(mixed ? mix[(size_t) orderAt] : orderAt, seconds);
    pauseWhenLoaded = pausedThere;
}

void Player::hold() {
    if (!paused) {
        togglePause();
    }
}

void Player::stop() {
    if (testing) {
        testing = false;
        sync.save();
    }
    finder.stop();
    feed.close();
    audio->stop();
}

void Player::load(const std::string &path, bool loop, double start) {
    loaded = false;
    looping = loop;
    reached = 0;
    position = start;
    duration = 0;
    smooth.reset();
    entry = audio->load(path, loop, start);
    audio->resume();
    paused = false;
    songVersion++;
}

void Player::playDemo(double start) {
    queueAt = libraryAt = -1;
    playingPath.clear();
    title = "Lava Deck demo";
    artist = "Built-in test song";
    load(demoFile, true, start);
    feed.open(demoFile);
}

int Player::findSong(const std::string &path) const {
    const auto found = byPath.find(path);
    return found == byPath.end() ? -1 : found->second;
}

void Player::startQueued(int index, double start) {
    queueAt = index;
    title = queue[(size_t) index].title;
    artist = queue[(size_t) index].info;
    playingPath = queue[(size_t) index].path;
    libraryAt = queueIsLibrary ? index : findSong(playingPath);
    load(playingPath, false, start);
    feed.open(playingPath);
}

void Player::playSong(int index) {
    if (index < 0 || index >= (int) library.size()) {
        return;
    }
    if (!queueIsLibrary) {
        queue = library;
        queueIsLibrary = true;
    }
    pick(index);
}

void Player::playFiles(const std::vector<Song> &list, int index) {
    if (index < 0 || index >= (int) list.size()) {
        return;
    }
    queue = list;
    queueIsLibrary = false;
    pick(index);
}

void Player::pick(int index) {
    if (shuffled) {
        deal(index);
    }
    if (loaded && !paused && queue[(size_t) index].path == playingPath) {
        queueAt = index;
        libraryAt = queueIsLibrary ? index : findSong(playingPath);
    } else {
        startQueued(index);
    }
}

void Player::deal(int first) {
    mix.resize(queue.size());
    std::iota(mix.begin(), mix.end(), 0);
    std::shuffle(mix.begin(), mix.end(), chance);
    mixAt = -1;
    const auto at = std::find(mix.begin(), mix.end(), first);
    if (at != mix.end()) {
        std::iter_swap(mix.begin(), at);
        mixAt = 0;
    }
}

void Player::setShuffled(bool on) {
    shuffled = on;
    if (on) {
        deal(queueAt);
    }
    listVersion++;
}

bool Player::toggleFavorite(const std::string &path) {
    const bool added = favorites.toggle(path);
    listVersion++;
    return added;
}

void Player::reloadFavorites() {
    if (favorites.reload()) {
        listVersion++;
        printf("Player: favorites changed on the home screen, now %d\n", favorites.count());
    }
}

void Player::step(int by) {
    if (queue.empty()) {
        return;
    }
    const int count = (int) queue.size();
    if (!shuffled) {
        startQueued(((queueAt < 0 ? 0 : queueAt + by) % count + count) % count);
        return;
    }
    mixAt = std::max(0, mixAt + by);
    if (mixAt >= count) {
        deal(-1);
        if (mix.front() == queueAt) {
            std::swap(mix.front(), mix.back());
        }
        mixAt = 0;
    }
    startQueued(mix[(size_t) mixAt]);
}

void Player::back() {
    step(position > 4 ? 0 : -1);
}

void Player::togglePause() {
    paused = !paused;
    paused ? audio->pause() : audio->resume();
}

void Player::setVolume(int percent) {
    volume = std::max(0, std::min(100, percent));
    SoundOut::setVolume(volume);
}

void Player::setAudio(int eqPreset, bool level) {
    eq = eqPreset >= 0 && eqPreset < EQ_PRESET_COUNT ? eqPreset : 0;
    leveling = level;
    SoundOut::set(eq, leveling);
    printf("Player: equalizer %s, leveling %s\n", EQ_NAMES[eq], leveling ? "on" : "off");
}

void Player::findMusic() {
    if (!finding) {
        finding = true;
        listVersion++;
        finder.start();
    }
}

void Player::takeTracks() {
    std::vector<std::string> tracks;
    if (!finding || testing || !finder.take(tracks)) {
        return;
    }
    finding = false;
    detailsPending = !tracks.empty();
    library.clear();
    artists.clear();
    albums.clear();
    folders.clear();
    byPath.clear();
    for (auto &path: tracks) {
        Song song;
        song.path = path;
        song.title = TrackFinder::titleFromPath(path);
        song.info = TrackFinder::infoFromPath(path);
        byPath[path] = (int) library.size();
        library.push_back(song);
    }
    libraryAt = playingPath.empty() ? -1 : findSong(playingPath);
    listVersion++;
    libraryVersion++;
    if (!queueIsLibrary) {
        return;
    }
    queue = library;
    queueAt = libraryAt;
    if (shuffled) {
        deal(queueAt);
    }
    if (queueAt < 0) {
        if (!library.empty()) {
            step(0);
        } else if (!playingPath.empty()) {
            playDemo();
        }
    }
}

static std::string folderName(const std::string &path) {
    const auto slash = path.rfind('/');
    const std::string folder = slash == std::string::npos ? "" : path.substr(0, slash);
    const auto parent = folder.rfind('/');
    return parent == std::string::npos ? folder : folder.substr(parent + 1);
}

static std::string lowered(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return std::tolower(c); });
    return text;
}

static std::string tidyArtist(const std::string &name) {
    size_t digits = 0;
    while (digits < name.size() && std::isdigit((unsigned char) name[digits])) {
        digits++;
    }
    if (digits >= 2 && digits <= 3 && digits + 1 < name.size() && name[digits] == '-' &&
        std::isalpha((unsigned char) name[digits + 1])) {
        return name.substr(digits + 1);
    }
    return name;
}

static int discFromFolder(const std::string &name) {
    const std::string text = lowered(name);
    for (const std::string word: {"disc", "disk", "cd"}) {
        for (auto at = text.find(word); at != std::string::npos; at = text.find(word, at + 1)) {
            if (at > 0 && std::isalpha((unsigned char) text[at - 1])) {
                continue;
            }
            size_t next = at + word.size();
            while (next < text.size() && std::string(" -_.#").find(text[next]) != std::string::npos) {
                next++;
            }
            size_t end = next;
            while (end < text.size() && std::isdigit((unsigned char) text[end])) {
                end++;
            }
            if (end > next && end - next <= 2) {
                return std::stoi(text.substr(next, end - next));
            }
        }
    }
    return 0;
}

void Player::takeDetails() {
    std::vector<SongTags> tags;
    if (!detailsPending || finding || !finder.takeTags(tags)) {
        return;
    }
    detailsPending = false;
    if (tags.size() != library.size()) {
        return;
    }
    struct Group {
        std::string artist, album;
        int year;
        std::vector<int> songs;
    };
    std::map<std::pair<std::string, std::string>, Group> groups;
    for (size_t i = 0; i < library.size(); i++) {
        Song &song = library[i];
        const SongTags &t = tags[i];
        const std::string trackArtist = tidyArtist(t.artist);
        std::string albumArtist = tidyArtist(t.albumArtist);
        const std::string marker = lowered(albumArtist);
        if (marker == "various artists" || marker == "various" || marker == "va" || marker == "v.a.") {
            albumArtist.clear();
        }
        const std::string artist = !albumArtist.empty() ? albumArtist : !trackArtist.empty() ? trackArtist : "Unknown artist";
        std::string album = t.album;
        if (album.empty()) {
            album = folderName(song.path);
        }
        if (!t.title.empty()) {
            song.title = t.title;
        }
        if (!trackArtist.empty() || !t.album.empty()) {
            song.info = (trackArtist.empty() ? artist : trackArtist) + "   |   " + album;
        }
        song.artist = trackArtist.empty() ? artist : trackArtist;
        song.album = album;
        song.track = t.track;
        song.disc = t.disc > 0 ? t.disc : discFromFolder(folderName(song.path));
        song.year = t.year;
        song.seconds = t.seconds;
        song.added = t.added;
        Group &group = groups[{lowered(artist), lowered(album)}];
        if (group.songs.empty()) {
            group.artist = artist;
            group.album = album;
            group.year = t.year;
        } else if (t.year > 0 && (group.year == 0 || t.year < group.year)) {
            group.year = t.year;
        }
        group.songs.push_back((int) i);
    }

    artists.clear();
    for (auto &entry: groups) {
        Group &group = entry.second;
        if (artists.empty() || lowered(artists.back().name) != entry.first.first) {
            artists.push_back({group.artist, 0, {}});
        }
        std::stable_sort(group.songs.begin(), group.songs.end(), [&](int a, int b) {
            const Song &x = library[(size_t) a], &y = library[(size_t) b];
            if (x.disc != y.disc) {
                return x.disc < y.disc;
            }
            if (x.track != y.track) {
                return x.track < y.track;
            }
            return TrackFinder::naturalLess(x.path, y.path);
        });
        Album album{group.album, group.artist, group.year, 0, group.songs, 0, ""};
        for (int index: album.songs) {
            album.seconds += library[(size_t) index].seconds;
            album.added = std::max(album.added, library[(size_t) index].added);
        }
        artists.back().songs += (int) album.songs.size();
        artists.back().added = std::max(artists.back().added, album.added);
        artists.back().albums.push_back(album);
    }
    std::stable_sort(artists.begin(), artists.end(), [](const Artist &a, const Artist &b) {
        return TrackFinder::naturalLess(a.name, b.name);
    });
    std::vector<Song> ordered;
    ordered.reserve(library.size());
    for (size_t a = 0; a < artists.size(); a++) {
        std::stable_sort(artists[a].albums.begin(), artists[a].albums.end(), [](const Album &x, const Album &y) {
            return x.year != y.year ? x.year < y.year : TrackFinder::naturalLess(x.name, y.name);
        });
        for (size_t b = 0; b < artists[a].albums.size(); b++) {
            for (int &index: artists[a].albums[b].songs) {
                Song song = library[(size_t) index];
                song.artistAt = (int) a;
                song.albumAt = (int) b;
                index = (int) ordered.size();
                ordered.push_back(song);
            }
        }
    }
    library = std::move(ordered);
    byPath.clear();
    albums.clear();
    folders.clear();
    std::map<std::string, int> folderAt;
    std::vector<int> byFile(library.size());
    for (size_t i = 0; i < library.size(); i++) {
        byPath[library[i].path] = (int) i;
        byFile[i] = (int) i;
    }
    std::map<std::pair<std::string, std::string>, int> albumAt;
    for (size_t i = 0; i < library.size(); i++) {
        const Song &song = library[i];
        std::string place = song.path.substr(0, song.path.rfind('/'));
        if (discFromFolder(folderName(song.path)) > 0) {
            place = place.substr(0, place.rfind('/'));
        }
        const std::pair<std::string, std::string> key{lowered(song.album), place};
        auto found = albumAt.find(key);
        if (found == albumAt.end()) {
            found = albumAt.emplace(key, (int) albums.size()).first;
            albums.push_back({song.album, artists[(size_t) song.artistAt].name, 0, 0, {}, 0, key.first + "|" + key.second});
        }
        Album &entry = albums[(size_t) found->second];
        if (artists[(size_t) song.artistAt].name != entry.artist) {
            entry.artist = "Various artists";
        }
        if (song.year > 0 && (entry.year == 0 || song.year < entry.year)) {
            entry.year = song.year;
        }
        entry.seconds += song.seconds;
        entry.added = std::max(entry.added, song.added);
        entry.songs.push_back((int) i);
    }
    std::stable_sort(albums.begin(), albums.end(), [](const Album &x, const Album &y) {
        if (TrackFinder::naturalLess(x.artist, y.artist)) {
            return true;
        }
        if (TrackFinder::naturalLess(y.artist, x.artist)) {
            return false;
        }
        return x.year != y.year ? x.year < y.year : TrackFinder::naturalLess(x.name, y.name);
    });
    for (size_t b = 0; b < albums.size(); b++) {
        std::stable_sort(albums[b].songs.begin(), albums[b].songs.end(), [&](int x, int y) {
            const Song &p = library[(size_t) x], &q = library[(size_t) y];
            if (p.disc != q.disc) {
                return p.disc < q.disc;
            }
            return p.track != q.track ? p.track < q.track : TrackFinder::naturalLess(p.path, q.path);
        });
        for (int index: albums[b].songs) {
            library[(size_t) index].anyAlbumAt = (int) b;
        }
    }
    std::sort(byFile.begin(), byFile.end(), [&](int x, int y) {
        return TrackFinder::naturalLess(library[(size_t) x].path, library[(size_t) y].path);
    });
    for (int index: byFile) {
        Song &song = library[(size_t) index];
        const std::string folder = song.path.substr(0, song.path.rfind('/'));
        auto found = folderAt.find(folder);
        if (found == folderAt.end()) {
            found = folderAt.emplace(folder, (int) folders.size()).first;
            folders.push_back({folderName(song.path), folder, {}, 0});
        }
        Folder &entry = folders[(size_t) found->second];
        entry.songs.push_back(index);
        entry.added = std::max(entry.added, song.added);
        song.folderAt = found->second;
    }
    libraryAt = playingPath.empty() ? -1 : findSong(playingPath);
    printf("Player: %zu artists, %zu albums, %zu folders\n", artists.size(), albums.size(), folders.size());
    if (queueIsLibrary) {
        queue = library;
        queueAt = libraryAt;
        if (shuffled) {
            deal(queueAt);
        }
    }
    listVersion++;
    libraryVersion++;
}

void Player::playSongs(const std::vector<int> &indexes, int position) {
    std::vector<Song> list;
    for (int index: indexes) {
        if (index >= 0 && index < (int) library.size()) {
            list.push_back(library[(size_t) index]);
        }
    }
    playFiles(list, position);
}

std::string Player::savedCover(const std::string &albumKey) const {
    unsigned long long hash = 14695981039346656037ull;
    for (const char c: albumKey) {
        hash = (hash ^ (unsigned char) c) * 1099511628211ull;
    }
    char name[32];
    snprintf(name, sizeof(name), "%016llx.jpg", hash);
    return coverFolder + name;
}

std::vector<CoverSearch::Album> Player::albumsForSearch() const {
    std::vector<CoverSearch::Album> list;
    for (size_t i = 0; i < albums.size(); i++) {
        const Album &album = albums[i];
        if (library[(size_t) album.songs.front()].album.empty()) {
            continue;
        }
        CoverSearch::Album out;
        out.name = album.name;
        out.artist = album.artist;
        out.various = album.artist == "Various artists";
        out.song = library[(size_t) album.songs.front()].title;
        out.request = albumCover((int) i);
        out.file = savedCover(album.key);
        out.tracks.push_back((int) album.songs.size());
        std::map<int, int> discs;
        for (int index: album.songs) {
            discs[library[(size_t) index].disc]++;
        }
        if (discs.size() > 1) {
            for (auto &disc: discs) {
                out.tracks.push_back(disc.second);
            }
        }
        list.push_back(out);
    }
    return list;
}

CoverRequest Player::songCover(int index) const {
    if (index < 0 || index >= (int) library.size()) {
        return {};
    }
    const Song &song = library[(size_t) index];
    return {"song|" + song.path, song.path,
            song.anyAlbumAt >= 0 ? savedCover(albums[(size_t) song.anyAlbumAt].key) : "", false};
}

CoverRequest Player::albumCover(int index) const {
    if (index < 0 || index >= (int) albums.size()) {
        return {};
    }
    const Album &album = albums[(size_t) index];
    return {"album|" + album.key, library[(size_t) album.songs.front()].path, savedCover(album.key),
            album.artist == "Various artists"};
}

CoverRequest Player::folderCover(int index) const {
    if (index < 0 || index >= (int) folders.size()) {
        return {};
    }
    const Folder &folder = folders[(size_t) index];
    CoverRequest request = songCover(folder.songs.front());
    request.key = "folder|" + folder.path;
    request.folderFirst = true;
    return request;
}

CoverRequest Player::playingCover() const {
    if (playingPath.empty()) {
        return {"demo", "", demoCover, false};
    }
    const int index = findSong(playingPath);
    return index >= 0 ? songCover(index) : CoverRequest{"song|" + playingPath, playingPath, "", false};
}

size_t Player::takeFed() {
    const size_t count = fed;
    fed = 0;
    return count;
}

void Player::update(double now, Milkdrop &milkdrop) {
    handleEvents();
    takeTracks();
    takeDetails();
    if (loaded) {
        position = audio->getPosition();
        duration = audio->getDuration();
        reached = std::max(reached, position);
        if (reached > 1) {
            failures = 0;
        }
        const double length = looping ? duration : 0;
        heard = sync.heardPosition(smooth.update(position, now, !paused, length), length, looping);
        if (!paused && !testing) {
            const size_t frames = feed.pull(heard, samples);
            milkdrop.addSamples(samples.data(), frames);
            pulse.add(samples.data(), frames, now);
            fed += frames;
        }
    }
    pulse.update(now);
    if (testing) {
        watchTest(now);
    }
}

void Player::handleEvents() {
    while (mpv_event *event = audio->poll()) {
        if (event->event_id == MPV_EVENT_NONE) {
            break;
        }
        if (event->event_id == MPV_EVENT_LOG_MESSAGE) {
            auto *message = (mpv_event_log_message *) event->data;
            printf("mpv [%s] %s: %s", message->prefix, message->level, message->text);
        } else if (event->event_id == MPV_EVENT_START_FILE) {
            startedEntry = ((mpv_event_start_file *) event->data)->playlist_entry_id;
        } else if (event->event_id == MPV_EVENT_FILE_LOADED) {
            if (entry >= 0 && startedEntry != entry) {
                continue;
            }
            loaded = true;
            if (pauseWhenLoaded) {
                pauseWhenLoaded = false;
                togglePause();
            }
            if (testing) {
                printf("Player: beeps loaded, %s, %s Hz, volume %s\n", audio->getText("current-ao").c_str(),
                       audio->getText("audio-params/samplerate").c_str(), audio->getText("volume").c_str());
            } else {
                readTags();
            }
        } else if (event->event_id == MPV_EVENT_END_FILE) {
            onEnd((const mpv_event_end_file *) event->data);
        }
    }
}

void Player::onEnd(const mpv_event_end_file *end) {
    if (!end || (end->reason != MPV_END_FILE_REASON_EOF && end->reason != MPV_END_FILE_REASON_ERROR)) {
        return;
    }
    const bool error = end->reason == MPV_END_FILE_REASON_ERROR;
    if (entry >= 0 ? end->playlist_entry_id != entry : !error && !loaded) {
        return;
    }
    const bool unplayed = reached < (duration > 0 ? std::min(1.0, duration * 0.5) : 1.0);
    if (testing) {
        printf("Player: beeps ended at %.1f s: %s\n", reached, error ? mpv_error_string(end->error) : "end of file");
        return;
    }
    if (error || unplayed) {
        printf("Player: \"%s\" did not play: %s\n", title.c_str(),
               error ? mpv_error_string(end->error) : "it ended as soon as it started");
        if (++failures >= MAX_FAILURES) {
            printf("Player: too many songs in a row did not play\n");
            if (queueAt >= 0) {
                playDemo();
            }
            return;
        }
    }
    if (queueAt >= 0) {
        step(1);
    }
}

void Player::readTags() {
    if (libraryAt >= 0 && library[(size_t) libraryAt].artistAt >= 0) {
        title = library[(size_t) libraryAt].title;
        artist = library[(size_t) libraryAt].info;
    } else if (queueAt >= 0) {
        const std::string tagTitle = audio->getText("metadata/by-key/title");
        std::string tagArtist = audio->getText("metadata/by-key/artist");
        const std::string album = audio->getText("metadata/by-key/album");
        if (!album.empty()) {
            tagArtist += tagArtist.empty() ? album : "   |   " + album;
        }
        if (!tagTitle.empty()) {
            title = tagTitle;
        }
        if (!tagArtist.empty()) {
            artist = tagArtist;
        }
        queue[(size_t) queueAt].title = title;
        queue[(size_t) queueAt].info = artist;
        listVersion++;
    }
    songVersion++;
    printf("Player: playing \"%s\" (%s, %.0f s)\n", title.c_str(), audio->getText("audio-codec-name").c_str(),
           audio->getDuration());
}

void Player::startTest() {
    if (testing) {
        return;
    }
    resumeAt = position;
    resumePaused = paused;
    testing = true;
    testFailed = false;
    testTries = 0;
    beeps = 0;
    SoundOut::setVolume(std::max(volume, TEST_VOLUME));
    feed.close();
    loadTest();
}

void Player::loadTest() {
    testMoved = testLogged = 0;
    testLast = -1;
    lastBeep = 0;
    load(testFile, true, 0);
}

void Player::stopTest() {
    if (!testing) {
        return;
    }
    testing = false;
    SoundOut::setVolume(volume);
    printf("Player: sync set to %s, %s%s, after %d beeps\n", sync.outputName(), sync.text().c_str(),
           sync.save() ? "" : " (not saved)", beeps);
    pauseWhenLoaded = resumePaused;
    const double start = std::max(0.0, resumeAt - 1.0);
    if (queueAt < 0) {
        playDemo(start);
    } else {
        load(playingPath, false, start);
        feed.open(playingPath);
    }
}

void Player::watchTest(double now) {
    if (testMoved <= 0) {
        testMoved = testLogged = now;
    }
    if (loaded && position != testLast) {
        testLast = position;
        testMoved = now;
    }
    const int beep = loaded ? (int) (heard / BEEP_SPACING) : 0;
    if (beep != lastBeep) {
        lastBeep = beep;
        beeps += beep > 0;
    }
    if (now - testLogged > 10) {
        testLogged = now;
        printf("Player: beeps at %.1f s, %d heard by now\n", position, beeps);
    }
    if (now - testMoved < 3 || testFailed) {
        return;
    }
    printf("Player: beeps are stuck at %.1f s (loaded %d, idle %s, paused %s, %s)\n", position, loaded,
           audio->getText("idle-active").c_str(), audio->getText("pause").c_str(), audio->getText("current-ao").c_str());
    if (++testTries > MAX_TEST_TRIES) {
        testFailed = true;
        return;
    }
    audio->stop();
    loadTest();
}

double Player::sinceBeep() const {
    return testing && loaded && heard >= BEEP_SPACING ? std::fmod(heard, BEEP_SPACING) : BEEP_SPACING;
}
