#ifndef SPIN_SORT_PANEL_H
#define SPIN_SORT_PANEL_H

#include "page.h"
#include "sorting.h"

class SortPanel : public c2d::Rectangle {
public:
    explicit SortPanel(const Ui &ui);

    void open(ListKind kind, const SortChoice &current);

    void close();

    bool isOpen() const { return opened; }

    bool onKeys(unsigned int pressed, unsigned int held, SortChoice &choice);

    static const char *hints() { return "Cross: Choose, again to reverse     Circle: Close"; }

private:
    static const int ROWS = 5;

    void refreshLook();

    const Ui &ui;
    c2d::RectangleShape *cursor;
    Label *labels[ROWS];
    Label *directions[ROWS];
    std::vector<SortOption> options;
    SortChoice chosen;
    int index = 0;
    bool opened = false;
};

#endif
