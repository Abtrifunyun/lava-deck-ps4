#ifndef SPIN_SONGS_PAGE_H
#define SPIN_SONGS_PAGE_H

#include "list_page.h"
#include "sort_panel.h"

class SongsPage : public ListPage {
public:
    SongsPage(SpinApp *app, bool favorites);

    void open() override;

    void refresh(double now) override;

    void onKeys(unsigned int pressed, unsigned int held) override;

protected:
    std::string songPath() const override;

    bool isAtTop() const override { return index == 0; }

    void redraw() override { select(index, false); }

    void onControl(Control control) override;

private:
    void build();

    void findPlaying();

    void select(int i, bool animate);

    bool canLookAgain() const;

    void showEmpty();

    void activate();

    const bool favorites;
    const ListKind kind;
    SortPanel *sortPanel;
    std::vector<int> order;
    int index = 0;
    unsigned int listVersion = 0, songVersion = 0, libraryVersion = 0;
    bool wasPaused = false, wasFinding = false, stale = true;
};

#endif
