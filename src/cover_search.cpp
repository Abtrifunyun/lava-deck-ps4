#include "cover_search.h"
#include "save_file.h"
#include "http.h"
#include "json.h"

#include <sys/stat.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <fstream>

static const int QUERY_SPACING = 1150;
static const int MAX_FAILURES = 4;
static const int MAX_ATTEMPTS = 7;
static const char *VARIOUS_ID = "89ad4ac3-39f7-470e-963a-56509c546377";

static long long milliseconds() {
    using namespace std::chrono;
    return duration_cast<std::chrono::milliseconds>(steady_clock::now().time_since_epoch()).count();
}

static std::string trimmed(const std::string &text) {
    const auto first = text.find_first_not_of(" -_,:");
    const auto last = text.find_last_not_of(" -_,:");
    return first == std::string::npos ? "" : text.substr(first, last - first + 1);
}

static bool isDiscMark(const std::string &text, size_t at, size_t &end) {
    static const char *words[] = {"cd", "disc", "disk"};
    for (const char *word: words) {
        size_t next = at;
        const char *c = word;
        while (*c && next < text.size() && std::tolower((unsigned char) text[next]) == *c) {
            c++;
            next++;
        }
        if (*c) {
            continue;
        }
        while (next < text.size() && text[next] == ' ') {
            next++;
        }
        const size_t digits = next;
        while (next < text.size() && std::isdigit((unsigned char) text[next])) {
            next++;
        }
        if (next > digits && next - digits <= 2) {
            end = next;
            return true;
        }
    }
    return false;
}

std::string CoverSearch::cleanName(const std::string &name) {
    std::string text = trimmed(name);
    size_t end = 0;
    if (isDiscMark(text, 0, end) && end < text.size() && !std::isalnum((unsigned char) text[end])) {
        const std::string rest = trimmed(text.substr(end));
        if (!rest.empty()) {
            text = rest;
        }
    }
    for (bool changed = true; changed;) {
        changed = false;
        if (!text.empty() && (text.back() == ']' || text.back() == ')')) {
            const auto open = text.rfind(text.back() == ']' ? '[' : '(');
            if (open != std::string::npos && open > 0) {
                const std::string rest = trimmed(text.substr(0, open));
                if (!rest.empty()) {
                    text = rest;
                    changed = true;
                }
            }
        }
        for (size_t at = text.size(); at-- > 1;) {
            if (text[at - 1] == ' ' && isDiscMark(text, at, end) && end == text.size()) {
                const std::string rest = trimmed(text.substr(0, at));
                if (!rest.empty()) {
                    text = rest;
                    changed = true;
                }
                break;
            }
        }
    }
    return text;
}

std::string CoverSearch::plain(const std::string &text) {
    std::string out;
    for (size_t i = 0; i < text.size(); i++) {
        const auto c = (unsigned char) text[i];
        if (std::isalnum(c) || c >= 0x80) {
            out += (char) std::tolower(c);
        } else if (c == '&') {
            out += "and";
        }
    }
    return out;
}

static std::string quoted(const std::string &text) {
    std::string out = "\"";
    for (const char c: text) {
        if (c == '"' || c == '\\') {
            out += '\\';
        }
        out += c;
    }
    return out + "\"";
}

static std::string escaped(const std::string &text) {
    static const char digits[] = "0123456789ABCDEF";
    std::string out;
    for (const char each: text) {
        const auto c = (unsigned char) each;
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out += (char) c;
        } else {
            out += '%';
            out += digits[c >> 4];
            out += digits[c & 15];
        }
    }
    return out;
}

CoverSearch::CoverSearch(Covers &c, const std::string &certificateFile, const std::string &saveFolder)
        : covers(c), certificates(certificateFile), folder(saveFolder) {}

CoverSearch::~CoverSearch() {
    stop();
}

void CoverSearch::stop() {
    stopping = true;
    if (worker.joinable()) {
        worker.join();
    }
}

void CoverSearch::start(const std::vector<Album> &albums) {
    if (isRunning()) {
        return;
    }
    stop();
    stopping = false;
    done = total = found = 0;
    state = State::Checking;
    worker = std::thread(&CoverSearch::run, this, albums);
}

void CoverSearch::pause(int wait) {
    const long long until = milliseconds() + wait;
    while (!stopping && milliseconds() < until) {
        std::this_thread::sleep_for(std::chrono::milliseconds(40));
    }
}

int CoverSearch::fetch(Http &http, const std::string &url, std::string &body) {
    int status = 0;
    for (int attempt = 0; attempt < MAX_ATTEMPTS && !stopping; attempt++) {
        status = http.get(url, body);
        if (status != 503 && status != 429) {
            break;
        }
        pause(1500 + attempt * 1000);
    }
    return status;
}

int CoverSearch::ask(Http &http, const std::string &kind, const std::string &query, std::string &body) {
    pause((int) std::max(0LL, lastQuery + QUERY_SPACING - milliseconds()));
    const int status = fetch(http, "https://musicbrainz.org/ws/2/" + kind + "/?fmt=json&limit=25&query=" + escaped(query),
                             body);
    lastQuery = milliseconds();
    return status;
}

static bool artistMatches(const Json &credits, const CoverSearch::Album &album) {
    const std::string wanted = CoverSearch::plain(album.artist);
    for (const Json &credit: credits.items()) {
        if (album.various ? credit["artist"]["id"].text() == VARIOUS_ID
                          : CoverSearch::plain(credit["name"].text()) == wanted ||
                            CoverSearch::plain(credit["artist"]["name"].text()) == wanted) {
            return true;
        }
    }
    return false;
}

static bool titleMatches(const std::string &title, const std::string &name, bool cutAllowed) {
    const std::string found = CoverSearch::plain(title), wanted = CoverSearch::plain(name);
    const std::string shortWanted = CoverSearch::plain(CoverSearch::cleanName(name));
    if (found == wanted || found == shortWanted || CoverSearch::plain(CoverSearch::cleanName(title)) == shortWanted) {
        return true;
    }
    return cutAllowed && name.size() >= 28 && name.size() <= 30 && found.compare(0, wanted.size(), wanted) == 0;
}

static void addLinks(const Json &release, std::vector<CoverSearch::Link> &links) {
    const Json &group = release["release-group"];
    int rank = group["primary-type"].text() == "Album" ? 0 : 4;
    rank += group["secondary-types"].items().empty() ? 0 : 2;
    const CoverSearch::Link found[] = {{"release-group/" + group["id"].text(), rank},
                                       {"release/" + release["id"].text(), rank + 1}};
    for (const CoverSearch::Link &link: found) {
        const bool known = std::any_of(links.begin(), links.end(),
                                       [&](const CoverSearch::Link &other) { return other.path == link.path; });
        if (link.path.back() != '/' && !known) {
            links.push_back(link);
        }
    }
}

int CoverSearch::findByTracks(Http &http, const Album &album, std::vector<Link> &links) {
    std::string body;
    const int status = ask(http, "release", "release:" + quoted(cleanName(album.name)) +
                                            (album.various ? std::string(" AND arid:") + VARIOUS_ID
                                                           : " AND artist:" + quoted(album.artist)), body);
    const Json answer = Json::parse(body);
    for (const Json &release: answer["releases"].items()) {
        std::vector<int> counts = {release["track-count"].number()};
        for (const Json &medium: release["media"].items()) {
            counts.push_back(medium["track-count"].number());
        }
        const bool tracksMatch = std::any_of(album.tracks.begin(), album.tracks.end(), [&](int wanted) {
            return std::find(counts.begin(), counts.end(), wanted) != counts.end();
        });
        if (tracksMatch && titleMatches(release["title"].text(), album.name, false) &&
            artistMatches(release["artist-credit"], album)) {
            addLinks(release, links);
        }
    }
    return status;
}

int CoverSearch::findBySong(Http &http, const Album &album, std::vector<Link> &links) {
    std::string body;
    const std::string song = cleanName(album.song);
    const int status = ask(http, "recording", "recording:" + quoted(song) + " AND release:" + quoted(cleanName(album.name)) +
                                              " AND artist:" + quoted(album.artist), body);
    const Json answer = Json::parse(body);
    for (const Json &recording: answer["recordings"].items()) {
        if (!artistMatches(recording["artist-credit"], album) || !titleMatches(recording["title"].text(), album.song, true)) {
            continue;
        }
        for (const Json &release: recording["releases"].items()) {
            if (titleMatches(release["title"].text(), album.name, true)) {
                addLinks(release, links);
            }
        }
    }
    return status;
}

int CoverSearch::lookUp(Http &http, const Album &album, std::string &picture) {
    if (album.artist == "Unknown artist" || cleanName(album.name).empty()) {
        return 404;
    }
    std::vector<Link> links;
    int status = 200;
    if (album.various || album.tracks.front() > 2) {
        status = findByTracks(http, album, links);
    }
    if (status == 200 && links.empty() && !album.various && !album.song.empty()) {
        status = findBySong(http, album, links);
    }
    if (status != 200) {
        return status;
    }
    std::stable_sort(links.begin(), links.end(), [](const Link &x, const Link &y) { return x.rank < y.rank; });
    if (links.size() > 6) {
        links.resize(6);
    }
    for (const Link &link: links) {
        if (stopping) {
            return 0;
        }
        status = fetch(http, "https://coverartarchive.org/" + link.path + "/front-500", picture);
        if (status == 200 && picture.size() > 500) {
            return 200;
        }
        if (status == 0) {
            return 0;
        }
    }
    picture.clear();
    return 404;
}

void CoverSearch::run(std::vector<Album> albums) {
    std::vector<Album> missing;
    for (const Album &album: albums) {
        if (stopping) {
            return;
        }
        if (!covers.hasLocal(album.request)) {
            missing.push_back(album);
        }
        done++;
        total = (int) albums.size();
    }
    printf("CoverSearch: %zu of %zu albums have no cover\n", missing.size(), albums.size());
    done = 0;
    total = (int) missing.size();
    state = State::Searching;
    mkdir(folder.c_str(), 0777);
    Http http(certificates, "LavaDeck/" + std::to_string(__VERSION_MAJOR__) + "." + std::to_string(__VERSION_MINOR__) +
                            " (PS4 homebrew music player)", stopping);
    int failures = 0;
    for (const Album &album: missing) {
        std::string picture;
        const int status = lookUp(http, album, picture);
        if (stopping) {
            return;
        }
        if (status == 200 && !picture.empty()) {
            const std::string part = album.file + ".part";
            {
                std::ofstream out(part, std::ios::binary | std::ios::trunc);
                out.write(picture.data(), (std::streamsize) picture.size());
                out.flush();
                if (!out) {
                    out.close();
                    std::remove(part.c_str());
                }
            }
            if (std::ifstream(part).good() && replaceFile(part, album.file)) {
                found++;
                covers.retryMissing();
            }
        }
        printf("CoverSearch: %s  \"%s\" by %s\n", status == 200 ? "found   " : status == 404 ? "no match" : "failed  ",
               album.name.c_str(), album.artist.c_str());
        failures = status == 200 || status == 404 ? 0 : failures + 1;
        if (failures >= MAX_FAILURES) {
            printf("CoverSearch: stopping, the last answer was %d\n", status);
            state = status == 0 ? State::Offline : State::Busy;
            return;
        }
        done++;
    }
    printf("CoverSearch: found %d of %d covers\n", found.load(), total.load());
    state = State::Done;
}
