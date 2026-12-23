#ifndef SPIN_LIBRARY_PAGE_H
#define SPIN_LIBRARY_PAGE_H

#include "list_page.h"
#include "player.h"
#include "sort_panel.h"

class LibraryPage : public ListPage {
public:
    explicit LibraryPage(SpinApp *app);

    void open() override;

    void refresh(double now) override;

    void onKeys(unsigned int pressed, unsigned int held) override;

protected:
    std::string songPath() const override;

    bool isAtTop() const override { return at[level] == 0; }

    void redraw() override { select(at[level], false); }

    void onControl(Control control) override;

private:
    ListKind kindAt(int which) const;

    ListKind kind() const { return kindAt(level); }

    bool onSongs() const;

    void build(int which);

    void select(int i, bool animate);

    void showEmpty();

    const Player::Album &openAlbum() const;

    void activate();

    void goUp();

    void openView(int view);

    void resort();

    SortPanel *sortPanel;
    std::vector<int> items[3];
    int at[3] = {0, 0, 0};
    int level = 0;
    int artist = 0;
    int artistAlbum = 0;
    int anyAlbum = 0;
    int folder = 0;
    unsigned int listVersion = 0, songVersion = 0, libraryVersion = 0;
    int shownDone = -1;
    bool wasPaused = false, wasFinding = false, stale = true;
};

#endif
