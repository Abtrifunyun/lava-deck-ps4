#ifndef SPIN_THEMES_H
#define SPIN_THEMES_H

#include <string>
#include <vector>

#include "theme.h"

class Themes {
public:
    enum class Place {
        Free,
        Installed,
        Usb,
        Locked
    };

    struct Item {
        Theme theme;
        Place place;
        std::string folder;
    };

    Themes(const std::string &appFolder, const std::string &saveFolder);

    void scan();

    bool changed() const;

    int takeNew();

    const std::string &getFolder() const { return ownFolder; }

    const std::vector<Item> &getItems() const { return items; }

    const Item *find(const std::string &id) const;

    bool install(const std::string &id);

    const std::string &getSupportLink() const { return supportLink; }

private:
    void put(const std::string &folder, Place place);

    std::string look() const;

    int unpack(const std::string &file);

    std::string freeFolder, ownFolder, supportLink, seen;
    std::vector<Item> items;
    int added = 0;
};

#endif
