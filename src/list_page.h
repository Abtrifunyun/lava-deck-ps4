#ifndef SPIN_LIST_PAGE_H
#define SPIN_LIST_PAGE_H

#include "list_view.h"
#include "now_playing.h"

class ListPage : public Page {
public:
    ListPage(SpinApp *app, const std::string &location, bool views, bool sort);

    void close() override;

protected:
    virtual std::string songPath() const = 0;

    virtual bool isAtTop() const = 0;

    virtual void redraw() = 0;

    virtual void onControl(Control) {}

    bool handleSides(unsigned int pressed, unsigned int held);

    void showHints(const std::string &cross);

    void showMessage(const std::string &text);

    ListView *list;
    NowPlaying *playing;

private:
    c2d::Text *message;
    bool onHeart = false;
};

#endif
