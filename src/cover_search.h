#ifndef SPIN_COVER_SEARCH_H
#define SPIN_COVER_SEARCH_H

#include "covers.h"

#include <atomic>
#include <string>
#include <thread>
#include <vector>

class Http;

class CoverSearch {
public:
    struct Album {
        std::string name;
        std::string artist;
        std::string song;
        bool various = false;
        std::vector<int> tracks;
        CoverRequest request;
        std::string file;
    };

    struct Link {
        std::string path;
        int rank;
    };

    enum class State {
        Idle,
        Checking,
        Searching,
        Done,
        Busy,
        Offline
    };

    CoverSearch(Covers &covers, const std::string &certificates, const std::string &folder);

    ~CoverSearch();

    void start(const std::vector<Album> &albums);

    void stop();

    bool isRunning() const { return state == State::Checking || state == State::Searching; }

    State getState() const { return state; }

    int getDone() const { return done; }

    int getTotal() const { return total; }

    int getFound() const { return found; }

    static std::string cleanName(const std::string &name);

    static std::string plain(const std::string &text);

private:
    void run(std::vector<Album> albums);

    int lookUp(Http &http, const Album &album, std::string &picture);

    int ask(Http &http, const std::string &kind, const std::string &query, std::string &body);

    int findByTracks(Http &http, const Album &album, std::vector<Link> &links);

    int findBySong(Http &http, const Album &album, std::vector<Link> &links);

    int fetch(Http &http, const std::string &url, std::string &body);

    void pause(int milliseconds);

    Covers &covers;
    std::string certificates, folder;
    std::thread worker;
    std::atomic<bool> stopping{false};
    std::atomic<State> state{State::Idle};
    std::atomic<int> done{0}, total{0}, found{0};
    long long lastQuery = 0;
};

#endif
