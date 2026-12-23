#ifndef SPIN_LIST_VIEW_H
#define SPIN_LIST_VIEW_H

#include <functional>
#include <vector>
#include "page.h"

class ListView : public c2d::Rectangle {
public:
    enum class Icon {
        None,
        Folder,
        Artist,
        Album
    };

    struct Entry {
        std::string title;
        std::string info;
        bool playing = false;
        Icon icon = Icon::None;
        CoverRequest cover;
        bool favorite = false;
        bool canFavorite = false;
    };

    ListView(const Ui &ui, Covers &covers, float width, float height);

    void setFocus(bool onList, bool onHeart);

    int pageSize() const { return (int) rows.size(); }

    void show(int index, int count, bool animate, const std::function<Entry(int)> &entryAt);

private:
    struct Row {
        c2d::Rectangle *view;
        c2d::RectangleShape *marker;
        c2d::Texture *icons[3];
        CoverView *cover;
        Label *title;
        Label *info;
        c2d::RectangleShape *heartBox;
        c2d::Texture *heart, *heartLine;
    };

    const Ui &ui;
    std::vector<Row> rows;
    Highlight *highlight;
    ScrollBar *scrollBar;
    float rowHeight, width;
    int page = -1;
    bool heartFocus = false;
};

#endif
