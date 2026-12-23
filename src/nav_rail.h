#ifndef SPIN_NAV_RAIL_H
#define SPIN_NAV_RAIL_H

#include <vector>
#include "ui.h"

class SpinApp;

class NavRail : public c2d::Rectangle {
public:
    enum class Item {
        Visuals,
        Search,
        Library,
        Songs,
        Favorites,
        Playlists,
        Files,
        Themes,
        Settings,
        About,
        Exit
    };

    explicit NavRail(SpinApp *app);

    void setActive(Item item);

    void setHints(const std::string &text);

    const std::string &getHints() const { return pageHints; }

    void focus();

    void unfocus();

    bool isFocused() const { return focused; }

    void onKeys(unsigned int pressed, unsigned int held);

private:
    struct Entry {
        Item item;
        c2d::Texture *icon;
        Label *label;
        float y;
    };

    void refreshLook();

    SpinApp *app;
    const Ui &ui;
    c2d::RectangleShape *shade, *panel, *cursor;
    Label *hints;
    std::vector<Entry> entries;
    std::string pageHints;
    int index = 0;
    Item active = Item::Visuals;
    bool focused = false;
};

#endif
