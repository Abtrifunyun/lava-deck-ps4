#ifndef SPIN_SONG_SEARCH_H
#define SPIN_SONG_SEARCH_H

#include <string>
#include <vector>

class SongSearch {
public:
    void clear() { songs.clear(); }

    void add(const std::string &title, const std::string &artist, const std::string &album);

    std::vector<int> find(const std::string &query) const;

    static std::string fold(const std::string &text);

private:
    struct Song {
        std::string title, artist, album, all, tight;
    };

    std::vector<Song> songs;
};

#endif
