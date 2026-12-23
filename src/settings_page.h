#ifndef SPIN_SETTINGS_PAGE_H
#define SPIN_SETTINGS_PAGE_H

#include <vector>
#include "page.h"

class SettingRows : public c2d::Rectangle {
public:
    explicit SettingRows(const Ui &ui, float width);

    void addRow(const std::string &label, const std::string &description);

    void select(int i);

    void setValue(int i, const std::string &value) { rows[(size_t) i].value->show(value); }

    int getIndex() const { return index; }

    float getBottom() const { return ROW_STEP * (float) rows.size(); }

private:
    static constexpr float ROW_STEP = 56;

    struct Row {
        Label *value;
        float y;
    };

    const Ui &ui;
    float width;
    c2d::RectangleShape *focusBox;
    std::vector<Row> rows;
    int index = 0;
};

class SettingsPage : public Page {
public:
    explicit SettingsPage(SpinApp *app);

    void open() override;

    void refresh(double now) override;

    void onKeys(unsigned int pressed, unsigned int held) override;

private:
    enum Row {
        SYNC_ROW,
        HOLD_ROW,
        FAVORITES_ROW,
        FIND_ROW,
        COVERS_ROW,
        KEEP_ROW,
        LAVA_ROW,
        EQ_ROW,
        LEVEL_ROW,
        PICTURE_ROW
    };

    SettingRows *rows;
};

#endif
