#ifndef SPIN_FAVORITE_SONGS_H
#define SPIN_FAVORITE_SONGS_H

#include <string>
#include <unordered_map>

std::string songKey(const std::string &path);

class FavoriteSongs {
public:
    explicit FavoriteSongs(const std::string &file) : file(file) {}

    void load();

    bool reload();

    bool toggle(const std::string &path);

    bool has(const std::string &path) const { return orderOf(path) > 0; }

    int orderOf(const std::string &path) const;

    int count() const { return (int) songs.size(); }

private:
    void save() const;

    std::string file;
    std::unordered_map<std::string, int> songs;
    int last = 0;
};

#endif
