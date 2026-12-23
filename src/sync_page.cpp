#include "sync_page.h"
#include "spin_app.h"

#include <algorithm>
#include <cmath>

using namespace c2d;

SyncPage::SyncPage(SpinApp *a) : Page(a, "SETTINGS", "Sync with the sound") {
    const float listWidth = ui.width - THEME_CONTENT_X - THEME_MARGIN - THEME_SIDE_W - THEME_SIDE_GAP;
    rows = new SettingRows(ui, listWidth);
    rows->setPosition(THEME_CONTENT_X * ui.s, (THEME_HEADER_H + 10) * ui.s);
    rows->addRow("Sound delay", "Left and Right change it by 10 ms. Hold to go faster.");
    rows->addRow("Speaker", "Each kind remembers its own delay. Left and Right switch it.");
    rows->addRow("Start over", "Cross puts this speaker's delay back to where it began.");
    SyncPage::add(rows);

    const float y = THEME_HEADER_H + 10 + rows->getBottom() + 24;
    const char *steps[] = {
            "Watch the light and listen for the beep.",
            "Light comes first: press Right.",
            "Beep comes first: press Left.",
            "Both together: press Circle. You are done.",
    };
    for (int i = 0; i < 4; i++) {
        ui.text(this, Medium, i == 0 ? THEME_TEXT : THEME_SOFT, THEME_CONTENT_X + 20, y + 32 * (float) i)->show(steps[i]);
    }

    const float x = ui.width - THEME_MARGIN - THEME_SIDE_W;
    const float lightHeight = THEME_SIDE_W * 9 / 16.0f;
    ui.box(this, THEME_TILE, x, THEME_HEADER_H + 10, THEME_SIDE_W, lightHeight);
    light = ui.box(this, THEME_ACCENT, x, THEME_HEADER_H + 10, THEME_SIDE_W, lightHeight);
    status = ui.text(this, Small, THEME_SOFT, x, THEME_HEADER_H + 10 + lightHeight + 14, THEME_SIDE_W);
    ui.text(this, Small, THEME_DIM, x, THEME_HEADER_H + 10 + lightHeight + 36, THEME_SIDE_W)
            ->show("The faint hum keeps your speaker awake.");
}

void SyncPage::open() {
    rows->select(0);
    showValues();
    app->getPlayer().startTest();
    app->getRail()->setHints("Up / Down: Choose     Left / Right: Change     Circle: Done");
}

void SyncPage::close() {
    app->getPlayer().stopTest();
}

void SyncPage::showValues() {
    const SyncSettings &sync = app->getPlayer().sync;
    rows->setValue(0, sync.text());
    rows->setValue(1, sync.outputName());
}

void SyncPage::refresh(double) {
    const Player &player = app->getPlayer();
    const double after = player.sinceBeep() - Player::BEEP_LENGTH;
    light->setAlpha((uint8_t) (255 * (after < 0 ? 1 : std::exp(-after / 0.06))));
    status->show(player.isTestStuck() ? "The test sound is not playing. Press Circle and try again."
                                      : player.getBeeps() > 0 ? "Beep " + std::to_string(player.getBeeps())
                                                              : "Starting the test sound");
}

void SyncPage::onKeys(unsigned int pressed, unsigned int held) {
    SyncSettings &sync = app->getPlayer().sync;
    if (held & Input::Key::Up) {
        rows->select(rows->getIndex() - 1);
    } else if (held & Input::Key::Down) {
        rows->select(rows->getIndex() + 1);
    } else if (rows->getIndex() == 0 && (held & (Input::Key::Left | Input::Key::Right))) {
        sync.change(held & Input::Key::Right ? 10 : -10);
    } else if (rows->getIndex() == 1 && (pressed & (Input::Key::Left | Input::Key::Right | Input::Key::Fire1))) {
        sync.nextOutput();
    } else if (rows->getIndex() == 2 && (pressed & Input::Key::Fire1)) {
        sync.reset();
    } else if (pressed & Input::Key::Fire2) {
        app->openItem(NavRail::Item::Settings);
        return;
    }
    showValues();
}
