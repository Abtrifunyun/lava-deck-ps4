#ifndef SPIN_PLAYLIST_MENU_H
#define SPIN_PLAYLIST_MENU_H

#include "keyboard.h"
#include "page.h"

class PlaylistMenu : public c2d::Rectangle {
public:
    explicit PlaylistMenu(SpinApp *app);

    void chooseFor(const std::string &song);

    void optionsFor(int list);

    void newList();

    bool isOpen() const { return state != State::Closed; }

    void onKeys(unsigned int pressed, unsigned int held);

private:
    enum class State { Closed, Choose, Options, Delete, Name };

    static const int ROWS = 9;

    void open(State next);

    void askName();

    void close();

    void refreshLook();

    int count() const;

    void activate();

    void saveName();

    SpinApp *app;
    const Ui &ui;
    Label *title, *about, *name;
    c2d::RectangleShape *cursor;
    Label *labels[ROWS];
    c2d::RectangleShape *frames[ROWS], *ticks[ROWS];
    Keyboard *keyboard;
    State state = State::Closed;
    std::string song, typed, pageHints;
    int index = 0, list = -1;
};

#endif
