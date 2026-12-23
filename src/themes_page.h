#ifndef SPIN_THEMES_PAGE_H
#define SPIN_THEMES_PAGE_H

#include "list_view.h"
#include "themes.h"

class ThemesPage : public Page {
public:
    explicit ThemesPage(SpinApp *app);

    void open() override;

    void refresh(double now) override;

    void onKeys(unsigned int pressed, unsigned int held) override;

private:
    void buildOffer();

    void select(int i, bool animate);

    void selectTheme(const std::string &id);

    void showPicture(const std::string &file);

    void showLive(const Theme &look);

    void activate();

    const Themes::Item &chosen() const;

    size_t owned() const;

    ListView *list;
    c2d::Rectangle *details, *offer, *card;
    c2d::C2DObject *live;
    c2d::RectangleShape *cardBox, *cardTrack, *cardFill, *cardKeys[3];
    Label *cardTitle, *cardText;
    c2d::Texture *picture = nullptr;
    Label *state, *about;
    std::string pictureFile;
    int index = 0, added = 0;
    double nextLook = 0;
    bool offering = false, failed = false;
};

#endif
