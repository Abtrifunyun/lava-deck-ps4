#ifndef SPIN_PLAYLISTS_PAGE_H
#define SPIN_PLAYLISTS_PAGE_H

#include "list_page.h"

class PlaylistsPage : public ListPage {
public:
    explicit PlaylistsPage(SpinApp *app);

    void open() override;

    void refresh(double now) override;

    void onKeys(unsigned int pressed, unsigned int held) override;

protected:
    std::string songPath() const override;

    bool isAtTop() const override { return index == 0; }

    void redraw() override { select(index, false); }

private:
    void build();

    int findSong(const std::string &key) const;

    void select(int i, bool animate);

    void activate();

    void leave();

    std::string opened;
    std::vector<int> firsts, counts, order;
    int index = 0, missing = 0;
    unsigned int listVersion = 0, songVersion = 0, playlistsVersion = 0;
    bool wasPaused = false, stale = true;
};

#endif
