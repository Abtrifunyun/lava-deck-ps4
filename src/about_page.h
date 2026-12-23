#ifndef SPIN_ABOUT_PAGE_H
#define SPIN_ABOUT_PAGE_H

#include "page.h"

class AboutPage : public Page {
public:
    explicit AboutPage(SpinApp *app);

    void open() override;

    void onKeys(unsigned int pressed, unsigned int held) override;
};

#endif
