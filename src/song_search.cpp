#include "song_search.h"

#include <algorithm>
#include <cctype>
#include <cstring>

static const unsigned FIRST_LATIN = 0xC0, LAST_LATIN = 0x17F;
static const char *const LATIN[LAST_LATIN - FIRST_LATIN + 1] = {
        "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i",
        "d", "n", "o", "o", "o", "o", "o", " ", "o", "u", "u", "u", "u", "y", "th", "ss",
        "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i",
        "d", "n", "o", "o", "o", "o", "o", " ", "o", "u", "u", "u", "u", "y", "th", "y",
        "a", "a", "a", "a", "a", "a", "c", "c", "c", "c", "c", "c", "c", "c", "d", "d",
        "d", "d", "e", "e", "e", "e", "e", "e", "e", "e", "e", "e", "g", "g", "g", "g",
        "g", "g", "g", "g", "h", "h", "h", "h", "i", "i", "i", "i", "i", "i", "i", "i",
        "i", "i", "ij", "ij", "j", "j", "k", "k", "k", "l", "l", "l", "l", "l", "l", "l",
        "l", "l", "l", "n", "n", "n", "n", "n", "n", "n", "n", "n", "o", "o", "o", "o",
        "o", "o", "oe", "oe", "r", "r", "r", "r", "r", "r", "s", "s", "s", "s", "s", "s",
        "s", "s", "t", "t", "t", "t", "t", "t", "u", "u", "u", "u", "u", "u", "u", "u",
        "u", "u", "u", "u", "w", "w", "y", "y", "y", "z", "z", "z", "z", "z", "z", "s"};

static unsigned nextLetter(const std::string &text, size_t &at) {
    const auto first = (unsigned char) text[at++];
    const int more = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : 0;
    unsigned code = more == 0 ? first : first & (0x3F >> more);
    for (int i = 0; i < more && at < text.size() && ((unsigned char) text[at] & 0xC0) == 0x80; i++) {
        code = code << 6 | ((unsigned char) text[at++] & 0x3F);
    }
    return code;
}

std::string SongSearch::fold(const std::string &text) {
    std::string out;
    for (size_t at = 0; at < text.size();) {
        const size_t from = at;
        const unsigned letter = nextLetter(text, at);
        if (letter == '\'' || letter == '`' || letter == 0xB4 || letter == 0x2018 || letter == 0x2019 ||
            (letter >= 0x300 && letter < 0x370)) {
            continue;
        }
        std::string part = " ";
        if (letter < 0x80) {
            if (std::isalnum((int) letter)) {
                part = (char) std::tolower((int) letter);
            } else if (letter == '&') {
                part = " and ";
            }
        } else if (letter >= FIRST_LATIN && letter <= LAST_LATIN) {
            part = LATIN[letter - FIRST_LATIN];
        } else if (letter > LAST_LATIN && !(letter >= 0x2000 && letter < 0x2070)) {
            part = text.substr(from, at - from);
        }
        for (const char c: part) {
            if (c != ' ' || (!out.empty() && out.back() != ' ')) {
                out += c;
            }
        }
    }
    if (!out.empty() && out.back() == ' ') {
        out.pop_back();
    }
    return out;
}

static std::string withoutSpaces(std::string text) {
    text.erase(std::remove(text.begin(), text.end(), ' '), text.end());
    return text;
}

static bool startsWith(const std::string &text, const std::string &with) {
    return text.compare(0, with.size(), with) == 0;
}

static bool startsWord(const std::string &text, const std::string &with) {
    return startsWith(text, with) || text.find(" " + with) != std::string::npos;
}

void SongSearch::add(const std::string &title, const std::string &artist, const std::string &album) {
    Song song{fold(title), fold(artist), fold(album), "", ""};
    song.all = song.title + "\n" + song.artist + "\n" + song.album;
    song.tight = withoutSpaces(song.all);
    songs.push_back(song);
}

std::vector<int> SongSearch::find(const std::string &query) const {
    const std::string wanted = fold(query), tight = withoutSpaces(wanted);
    std::vector<std::string> words;
    for (size_t at = 0; at < wanted.size();) {
        const size_t end = std::min(wanted.find(' ', at), wanted.size());
        words.push_back(wanted.substr(at, end - at));
        at = end + 1;
    }
    std::vector<int> found;
    if (words.empty()) {
        return found;
    }
    std::vector<int> ranks(songs.size());
    for (size_t i = 0; i < songs.size(); i++) {
        const Song &song = songs[i];
        const bool all = std::all_of(words.begin(), words.end(), [&](const std::string &word) {
            return song.all.find(word) != std::string::npos;
        });
        if (!all && song.tight.find(tight) == std::string::npos) {
            continue;
        }
        ranks[i] = startsWith(song.title, wanted) ? 0
                   : startsWord(song.title, wanted) ? 1
                   : startsWith(song.artist, wanted) ? 2
                   : startsWord(song.artist, wanted) ? 3
                   : startsWord(song.album, wanted) ? 4
                   : std::all_of(words.begin(), words.end(), [&](const std::string &word) {
                         return startsWord(song.title, word) || startsWord(song.artist, word) || startsWord(song.album, word);
                     }) ? 5 : 6;
        found.push_back((int) i);
    }
    std::stable_sort(found.begin(), found.end(), [&](int x, int y) {
        const Song &p = songs[(size_t) x], &q = songs[(size_t) y];
        const int a = ranks[(size_t) x], b = ranks[(size_t) y];
        if (a != b) {
            return a < b;
        }
        if ((a == 2 || a == 3) && p.artist != q.artist) {
            return p.artist < q.artist;
        }
        return p.title < q.title;
    });
    return found;
}
