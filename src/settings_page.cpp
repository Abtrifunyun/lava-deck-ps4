#include "settings_page.h"
#include "eq_presets.h"
#include "network.h"
#include "spin_app.h"

#include <algorithm>

using namespace c2d;

SettingRows::SettingRows(const Ui &u, float w) : Rectangle(Vector2f{w * u.s, 10}), ui(u), width(w) {
    focusBox = ui.box(this, THEME_TILE, 0, 0, width, 52);
    ui.box(focusBox, THEME_ACCENT, 0, 0, 4, 52);
}

void SettingRows::addRow(const std::string &label, const std::string &description) {
    const float y = ROW_STEP * (float) rows.size();
    ui.text(this, Medium, THEME_TEXT, 20, y + 5, width - 260)->show(label);
    ui.text(this, Small, THEME_DIM, 20, y + 31, width - 220)->show(description);
    rows.push_back({ui.text(this, Medium, THEME_ACCENT, width - 20, y + 24, 240, Origin::Right), y});
}

void SettingRows::select(int i) {
    index = std::max(0, std::min(i, (int) rows.size() - 1));
    focusBox->setPosition(0, rows[(size_t) index].y * ui.s);
}

SettingsPage::SettingsPage(SpinApp *a) : Page(a, "LAVA DECK", "Settings") {
    rows = new SettingRows(ui, ui.width - THEME_CONTENT_X - 40);
    rows->setPosition(THEME_CONTENT_X * ui.s, (THEME_HEADER_H + 10) * ui.s);
    rows->addRow("Sync with the sound", "Line the visuals up with your speaker, using a light and a beep");
    rows->addRow("Stay on one visual", "Keep the current visual instead of changing every 28 seconds");
    rows->addRow("Play only favorite visuals", "Press Cross on the full-screen visuals to mark the ones you like");
    rows->addRow("Look for music again", "Check USB drives and /data/Music for songs");
    rows->addRow("Get missing covers", "Sends album, artist and song names to MusicBrainz, only where a cover is missing");
    rows->addRow("Keep playing when you leave", "The music goes on in the home screen and in games, until you come back here");
    rows->addRow("Lava Lamp follows the music", "The wax glows and jumps with the bass, in the Lava Lamp theme");
    rows->addRow("Equalizer", "Tone for all playback, in the app and in the background");
    rows->addRow("Volume leveling", "Even out loud and quiet songs to a steady level");
    if (isProMode()) {
        rows->addRow("Picture size", app->getPicture().isOffered()
                                     ? "4K starts with the next launch and asks whether it looks right"
                                     : "4K needs the PS4's video output resolution set to 2160p");
    }
    SettingsPage::add(rows);
}

void SettingsPage::open() {
    app->getRail()->setHints("Cross: Change     Circle: Back     Left: Menu");
}

void SettingsPage::refresh(double) {
    const Player &player = app->getPlayer();
    const size_t songs = player.getSongs().size();
    rows->setValue(SYNC_ROW, std::string(player.sync.outputName()) + ", " + player.sync.text());
    rows->setValue(HOLD_ROW, app->getMilkdrop().isHeld() ? "On" : "Off");
    const CoverSearch &search = app->getCoverSearch();
    const std::string found = std::to_string(search.getFound()) + " found";
    const std::string count = std::to_string(search.getDone()) + " / " + std::to_string(search.getTotal());
    switch (search.getState()) {
        case CoverSearch::State::Idle:
            rows->setValue(COVERS_ROW, "Start");
            break;
        case CoverSearch::State::Checking:
            rows->setValue(COVERS_ROW, "Checking");
            break;
        case CoverSearch::State::Searching:
            rows->setValue(COVERS_ROW, count + ", " + found);
            break;
        case CoverSearch::State::Done:
            rows->setValue(COVERS_ROW, "Done, " + found);
            break;
        case CoverSearch::State::Busy:
            rows->setValue(COVERS_ROW, "Try later, " + found);
            break;
        case CoverSearch::State::Offline:
            rows->setValue(COVERS_ROW, "No connection, " + found);
            break;
    }
    const int favorites = app->getMilkdrop().favoriteCount();
    rows->setValue(FAVORITES_ROW, favorites == 0 ? "No favorites yet" : (app->getMilkdrop().isFavoritesOnly() ? "On, " : "Off, ") +
                                                        std::to_string(favorites) + (favorites == 1 ? " favorite" : " favorites"));
    rows->setValue(KEEP_ROW, app->getView().keepPlaying ? "On" : "Off");
    rows->setValue(LAVA_ROW, app->getView().lavaMusic ? "On" : "Off");
    rows->setValue(EQ_ROW, EQ_NAMES[app->getView().eq % EQ_PRESET_COUNT]);
    rows->setValue(LEVEL_ROW, app->getView().leveling ? "On" : "Off");
    if (isProMode()) {
        rows->setValue(PICTURE_ROW, app->getPicture().text());
    }
    rows->setValue(FIND_ROW, player.isFinding() ? "Looking" : std::to_string(songs) + (songs == 1 ? " song" : " songs"));
}

void SettingsPage::onKeys(unsigned int pressed, unsigned int held) {
    if (held & Input::Key::Up) {
        rows->select(rows->getIndex() - 1);
    } else if (held & Input::Key::Down) {
        rows->select(rows->getIndex() + 1);
    } else if (pressed & Input::Key::Fire1) {
        if (rows->getIndex() == SYNC_ROW) {
            app->openSync();
        } else if (rows->getIndex() == HOLD_ROW) {
            app->getMilkdrop().toggleHold();
        } else if (rows->getIndex() == FAVORITES_ROW) {
            app->setFavoriteVisualsOnly(!app->getMilkdrop().isFavoritesOnly());
        } else if (rows->getIndex() == FIND_ROW) {
            app->getPlayer().findMusic();
        } else if (rows->getIndex() == KEEP_ROW) {
            app->toggleKeepPlaying();
        } else if (rows->getIndex() == LAVA_ROW) {
            app->toggleLavaMusic();
        } else if (rows->getIndex() == EQ_ROW) {
            app->cycleEq();
        } else if (rows->getIndex() == LEVEL_ROW) {
            app->toggleLeveling();
        } else if (rows->getIndex() == PICTURE_ROW) {
            app->getPicture().toggle();
        } else if (!app->getPlayer().getAlbums().empty()) {
            app->getCoverSearch().start(app->getPlayer().albumsForSearch());
        }
    } else if (pressed & Input::Key::Fire2) {
        app->openList();
    } else if (pressed & Input::Key::Left) {
        app->getRail()->focus();
    }
}
