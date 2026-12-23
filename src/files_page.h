#ifndef SPIN_FILES_PAGE_H
#define SPIN_FILES_PAGE_H

#include "list_page.h"

class FilesPage : public ListPage {
public:
    explicit FilesPage(SpinApp *app);

    void open() override;

    void refresh(double now) override;

    void onKeys(unsigned int pressed, unsigned int held) override;

protected:
    std::string songPath() const override;

    bool isAtTop() const override { return false; }

    void redraw() override { select(index, false); }

private:
    struct Item {
        std::string name;
        std::string path;
        std::string info;
        bool folder;
    };

    void showPlaces(const std::string &selectPath);

    bool showFolder(const std::string &folder, const std::string &selectName);

    void select(int i, bool animate);

    void activate();

    void goUp();

    std::string locationText() const;

    std::vector<Item> items;
    std::string path, root, rootName;
    int index = 0;
    unsigned int songVersion = 0, listVersion = 0;
    bool wasPaused = false;
};

#endif
