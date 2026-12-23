#ifndef SPIN_PLAYLISTS_H
#define SPIN_PLAYLISTS_H

#include <string>
#include <vector>

class Playlists {
public:
    struct List {
        std::string name;
        std::string file;
        std::vector<std::string> songs;
    };

    explicit Playlists(const std::string &folder) : folder(folder) {}

    void load();

    const std::vector<List> &all() const { return lists; }

    int create(const std::string &name);

    bool rename(int index, const std::string &name);

    bool remove(int index);

    bool has(int index, const std::string &song) const;

    bool toggle(int index, const std::string &song);

    unsigned int getVersion() const { return version; }

    static std::string cleanName(const std::string &name);

private:
    int findName(const std::string &name) const;

    bool save(const List &list) const;

    int place(const std::string &file);

    std::string folder;
    std::vector<List> lists;
    unsigned int version = 1;
};

#endif
