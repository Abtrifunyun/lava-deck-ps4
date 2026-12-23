#ifndef SPIN_SEARCH_PAGE_H
#define SPIN_SEARCH_PAGE_H

#include "keyboard.h"
#include "list_view.h"
#include "song_search.h"

class SearchPage : public Page {
public:
    explicit SearchPage(SpinApp *app);

    void open() override;

    void refresh(double now) override;

    void onKeys(unsigned int pressed, unsigned int held) override;

private:
    enum class Focus { Keys, List, Heart };

    void search();

    void select(int i, bool animate);

    std::string songPath() const;

    void play();

    ListView *list;
    Keyboard *keyboard;
    c2d::Text *message;
    SongSearch songs;
    std::string query;
    std::vector<int> found;
    Focus focus = Focus::Keys;
    int index = 0;
    unsigned int listVersion = 0, songVersion = 0, libraryVersion = 0;
    bool wasPaused = false, stale = true;
};

#endif
