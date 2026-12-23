#ifndef SPIN_SYNC_PAGE_H
#define SPIN_SYNC_PAGE_H

#include "settings_page.h"

class SyncPage : public Page {
public:
    explicit SyncPage(SpinApp *app);

    void open() override;

    void close() override;

    void refresh(double now) override;

    void onKeys(unsigned int pressed, unsigned int held) override;

private:
    void showValues();

    SettingRows *rows;
    c2d::RectangleShape *light;
    Label *status;
};

#endif
