#ifndef SPIN_APP_H
#define SPIN_APP_H

#include "buttons.h"
#include "cover_search.h"
#include "covers.h"
#include "home_player.h"
#include "milkdrop.h"
#include "nav_rail.h"
#include "page.h"
#include "picture_size.h"
#include "player.h"
#include "playlist_menu.h"
#include "playlists.h"
#include "sorting.h"
#include "themes.h"

class Backdrop;

class KeepPicture;

class SpinApp : public c2d::C2DRenderer {
public:
    SpinApp(PictureSize &picture, const std::string &saveFolder);

    bool isRunning() const { return running; }

    void startVisuals();

    void stopAudio();

    void openItem(NavRail::Item item);

    void openSync();

    void openList();

    void toggleShuffle();

    void toggleLavaMusic();

    void toggleKeepPlaying();

    void cycleEq();

    void toggleLeveling();

    void useTheme(const std::string &id);

    bool press(Control control, unsigned int pressed, unsigned int held);

    void showControls(Buttons &buttons, VolumeBar &volume) const;

    std::string describe(Control control) const;

    void setFavoriteVisualsOnly(bool only);

    const Ui &getUi() const { return ui; }

    Player &getPlayer() { return *player; }

    ViewSettings &getView() { return *view; }

    Covers &getCovers() { return *covers; }

    Themes &getThemes() { return *themes; }

    PictureSize &getPicture() { return picture; }

    CoverSearch &getCoverSearch() { return *coverSearch; }

    Milkdrop &getMilkdrop() { return milkdrop; }

    NavRail *getRail() { return rail; }

    Playlists &getPlaylists() { return playlists; }

    PlaylistMenu *getMenu() { return menu; }

protected:
    void onUpdate() override;

private:
    void buildScreens();

    void applyTheme();

    void show(Screen *next, NavRail::Item item);

    bool isSteering() const;

    void handleKeys(double now);

    void steerVisuals();

    void logSpeed(double now);

    PictureSize &picture;
    std::string saves;
    Ui ui;
    Milkdrop milkdrop;
    Player *player = nullptr;
    ViewSettings *view = nullptr;
    Covers *covers = nullptr;
    CoverSearch *coverSearch = nullptr;
    HomePlayer homePlayer;
    Playlists playlists;
    PlaylistMenu *menu = nullptr;
    Themes *themes = nullptr;
    Backdrop *backdrop = nullptr;
    KeepPicture *keep = nullptr;
    NavRail *rail = nullptr;
    Screen *visuals = nullptr, *search = nullptr, *playlistsPage = nullptr, *library = nullptr, *songs = nullptr, *favorites = nullptr, *files = nullptr, *themesPage = nullptr, *settings = nullptr, *sync = nullptr, *about = nullptr;
    Screen *screen = nullptr;
    NavRail::Item lastList = NavRail::Item::Library;
    unsigned int oldKeys = 0, oldButtons = 0;
    double repeatAt = 0, heldSince = 0, speedStart = 0, keepUntil = 0;
    int frames = 0;
    bool running = true, started = false, newTheme = false, volumeChanged = false;
};

#endif
