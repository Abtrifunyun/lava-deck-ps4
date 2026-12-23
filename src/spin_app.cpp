#include "spin_app.h"
#include "about_page.h"
#include "backdrop.h"
#include "files_page.h"
#include "keep_picture.h"
#include "backdrop.h"
#include "library_page.h"
#include "settings_page.h"
#include "playlists_page.h"
#include "search_page.h"
#include "songs_page.h"
#include "sync_page.h"
#include "themes_page.h"
#include "visuals_screen.h"
#include "eq_presets.h"

#include <cmath>
#include <cstdio>

using namespace c2d;

static const double KEEP_SECONDS = 20;

SpinApp::SpinApp(PictureSize &pictureSize, const std::string &saveFolder)
        : C2DRenderer({(float) pictureSize.width(), (float) pictureSize.height()}), picture(pictureSize),
          saves(saveFolder), homePlayer(saveFolder.substr(0, saveFolder.rfind('/')) + "/ShellCompanion/ps4"),
          playlists(saveFolder + "/playlists") {
    const Vector2f size = getSize();
    if (!available) {
        printf("Spin: no graphics, closing\n");
        running = false;
        return;
    }
    setClearColor(Color::Black);
    ui.start(size, getIo()->getRomFsPath() + "skin/");
    player = new Player(getIo()->getRomFsPath(), saves);
    playlists.load();
    view = new ViewSettings(saves + "/view.txt");
    view->load();
    player->setShuffled(view->shuffled);
    player->setVolume(view->volume);
    player->setAudio(view->eq, view->leveling);
    homePlayer.writeAudio(view->eq, view->leveling);
    covers = new Covers((int) (THEME_THUMB * ui.s + 0.5f), (int) (THEME_BIG_COVER * ui.s + 0.5f));
    coverSearch = new CoverSearch(*covers, getIo()->getRomFsPath() + "cacert.pem", saves + "/covers");
    themes = new Themes(getIo()->getRomFsPath(), saves);
    useTheme(view->theme);
    newTheme = false;
    buildScreens();
    player->start(homePlayer.start(view->keepPlaying));
    show(library, NavRail::Item::Library);
}

void SpinApp::buildScreens() {
    backdrop = new Backdrop(getSize());
    add(backdrop);
    rail = new NavRail(this);
    visuals = new VisualsScreen(this);
    library = new LibraryPage(this);
    songs = new SongsPage(this, false);
    favorites = new SongsPage(this, true);
    files = new FilesPage(this);
    themesPage = new ThemesPage(this);
    search = new SearchPage(this);
    playlistsPage = new PlaylistsPage(this);
    settings = new SettingsPage(this);
    sync = new SyncPage(this);
    about = new AboutPage(this);
    for (Screen *each: {visuals, search, playlistsPage, library, songs, favorites, files, themesPage, settings, sync, about}) {
        add(each);
    }
    add(rail);
    menu = new PlaylistMenu(this);
    add(menu);
    keep = new KeepPicture(ui, getSize());
    add(keep);
}

void SpinApp::useTheme(const std::string &id) {
    const Themes::Item *item = themes->find(id);
    if (item && item->place == Themes::Place::Usb) {
        Theme installed;
        if (installed.read(themes->getFolder() + "/" + id)) {
            theme = installed;
            newTheme = true;
            return;
        }
    }
    if (!item || item->place == Themes::Place::Locked || item->place == Themes::Place::Usb) {
        item = themes->getItems().empty() ? nullptr : &themes->getItems().front();
    }
    if (item) {
        theme = item->theme;
        newTheme = true;
    }
}

void SpinApp::applyTheme() {
    newTheme = false;
    if (view->theme != theme.id) {
        view->theme = theme.id;
        view->save();
    }
    screen->close();
    screen = nullptr;
    for (C2DObject *each: std::initializer_list<C2DObject *>{visuals, search, playlistsPage, menu, library, songs, favorites, files, themesPage, settings,
                                                            sync, about, rail, backdrop, keep}) {
        delete each;
    }
    buildScreens();
    show(themesPage, NavRail::Item::Themes);
    keep->setVisibility(keepUntil > 0 ? Visibility::Visible : Visibility::Hidden);
    printf("Spin: theme %s\n", theme.id.c_str());
}

void SpinApp::startVisuals() {
    if (running) {
        milkdrop.setFavoritesOnly(view->favoritesOnly);
        milkdrop.start((int) getSize().x, (int) getSize().y, getIo()->getRomFsPath() + "milkdrop", saves);
        started = true;
        visuals->open();
        if (picture.needsConfirm()) {
            keepUntil = timeNow() + KEEP_SECONDS;
            keep->setVisibility(Visibility::Visible);
        }
    }
}

void SpinApp::stopAudio() {
    if (coverSearch) {
        coverSearch->stop();
    }
    if (covers) {
        covers->stop();
    }
    homePlayer.stop();
    if (player) {
        player->stop();
    }
}

void SpinApp::show(Screen *next, NavRail::Item item) {
    if (screen) {
        screen->close();
        screen->setVisibility(Visibility::Hidden);
    }
    screen = next;
    if (next == library || next == songs || next == favorites || next == files || next == search ||
        next == playlistsPage) {
        lastList = item;
    }
    rail->setActive(item);
    screen->open();
    screen->setVisibility(Visibility::Visible);
    milkdrop.restartSpeedCheck();
}

void SpinApp::openItem(NavRail::Item item) {
    switch (item) {
        case NavRail::Item::Visuals:
            show(visuals, item);
            break;
        case NavRail::Item::Search:
            show(search, item);
            break;
        case NavRail::Item::Library:
            show(library, item);
            break;
        case NavRail::Item::Playlists:
            show(playlistsPage, item);
            break;
        case NavRail::Item::Songs:
            show(songs, item);
            break;
        case NavRail::Item::Favorites:
            show(favorites, item);
            break;
        case NavRail::Item::Files:
            show(files, item);
            break;
        case NavRail::Item::Themes:
            show(themesPage, item);
            break;
        case NavRail::Item::Settings:
            show(settings, item);
            break;
        case NavRail::Item::About:
            show(about, item);
            break;
        case NavRail::Item::Exit:
            running = false;
            break;
    }
}

void SpinApp::openList() {
    openItem(lastList);
}

void SpinApp::setFavoriteVisualsOnly(bool only) {
    milkdrop.setFavoritesOnly(only);
    if (view->favoritesOnly != milkdrop.isFavoritesOnly()) {
        view->favoritesOnly = milkdrop.isFavoritesOnly();
        view->save();
    }
}

void SpinApp::toggleLavaMusic() {
    view->lavaMusic = !view->lavaMusic;
    view->save();
}

void SpinApp::toggleKeepPlaying() {
    view->keepPlaying = !view->keepPlaying;
    view->save();
}

void SpinApp::cycleEq() {
    view->eq = (view->eq + 1) % EQ_PRESET_COUNT;
    view->save();
    player->setAudio(view->eq, view->leveling);
    homePlayer.writeAudio(view->eq, view->leveling);
}

void SpinApp::toggleLeveling() {
    view->leveling = !view->leveling;
    view->save();
    player->setAudio(view->eq, view->leveling);
    homePlayer.writeAudio(view->eq, view->leveling);
}

void SpinApp::toggleShuffle() {
    view->shuffled = !player->isShuffled();
    view->save();
    player->setShuffled(view->shuffled);
}

bool SpinApp::press(Control control, unsigned int pressed, unsigned int held) {
    if (control == Control::Quieter || control == Control::Louder) {
        if (held & Input::Key::Fire1) {
            player->setVolume(player->getVolume() + (control == Control::Louder ? 5 : -5));
            view->volume = player->getVolume();
            volumeChanged = true;
        }
        return true;
    }
    if (!(pressed & Input::Key::Fire1)) {
        return false;
    }
    switch (control) {
        case Control::FullScreen:
            openItem(NavRail::Item::Visuals);
            return true;
        case Control::Shuffle:
            toggleShuffle();
            return true;
        case Control::Previous:
            player->back();
            return true;
        case Control::Play:
            player->togglePause();
            return true;
        case Control::Next:
            player->step(1);
            return true;
        case Control::Favorite:
            if (!player->getPlayingPath().empty()) {
                player->toggleFavorite(player->getPlayingPath());
            }
            return true;
        case Control::LastVisual:
            milkdrop.previous();
            return true;
        case Control::NextVisual:
            milkdrop.next(true);
            return true;
        case Control::LikeVisual:
            milkdrop.toggleFavorite();
            setFavoriteVisualsOnly(milkdrop.isFavoritesOnly());
            return true;
        case Control::OnlyLiked:
            setFavoriteVisualsOnly(!milkdrop.isFavoritesOnly());
            return true;
        case Control::KeepVisual:
            milkdrop.toggleHold();
            return true;
        default:
            return false;
    }
}

void SpinApp::showControls(Buttons &buttons, VolumeBar &volume) const {
    buttons.setOn(Control::Shuffle, player->isShuffled());
    buttons.setOn(Control::Play, player->isPaused());
    buttons.setOn(Control::Favorite, player->isFavoritePlaying());
    buttons.setText(Control::LastVisual, "Previous visual");
    buttons.setText(Control::NextVisual, "Next visual");
    buttons.setText(Control::LikeVisual, milkdrop.isFavorite() ? "\u2665 Favorite visual" : "Favorite visual");
    buttons.setText(Control::OnlyLiked, milkdrop.isFavoritesOnly() ? "Only favorites: On" : "Only favorites: Off");
    buttons.setText(Control::KeepVisual, milkdrop.isHeld() ? "Stay on this: On" : "Stay on this: Off");
    buttons.setOn(Control::LikeVisual, milkdrop.isFavorite());
    buttons.setOn(Control::OnlyLiked, milkdrop.isFavoritesOnly());
    buttons.setOn(Control::KeepVisual, milkdrop.isHeld());
    volume.show(player->getVolume());
}

std::string SpinApp::describe(Control control) const {
    switch (control) {
        case Control::Artists:
            return "Show the library by artist";
        case Control::Albums:
            return "Show the library by album";
        case Control::Folders:
            return "Show the library by folder";
        case Control::Sort:
            return "Change the order of the list";
        case Control::FullScreen:
            return "Fill the screen with the visuals";
        case Control::Shuffle:
            return player->isShuffled() ? "Shuffle is on" : "Shuffle is off";
        case Control::Previous:
            return "Previous song";
        case Control::Play:
            return player->isPaused() ? "Play" : "Pause";
        case Control::Next:
            return "Next song";
        case Control::Favorite:
            return player->getPlayingPath().empty() ? "The demo song can't be a favorite"
                                                    : player->isFavoritePlaying() ? "Remove this song from your favorites"
                                                                                  : "Add this song to your favorites";
        case Control::Quieter:
            return "Turn it down. Hold Cross to go faster.";
        case Control::Louder:
            return "Turn it up. Hold Cross to go faster.";
        case Control::LastVisual:
            return "Go back to the visual before this one";
        case Control::NextVisual:
            return "Change to another visual";
        case Control::LikeVisual:
            return milkdrop.isFavorite() ? "Remove this visual from your favorites" : "Add this visual to your favorites";
        case Control::OnlyLiked:
            return milkdrop.favoriteCount() == 0 ? "Add a favorite visual first"
                                                 : milkdrop.isFavoritesOnly() ? "Showing only your favorite visuals"
                                                                              : "Show only your favorite visuals";
        case Control::KeepVisual:
            return milkdrop.isHeld() ? "Staying on this visual" : "Stay on this visual instead of changing every 28 seconds";
        default:
            return "";
    }
}

void SpinApp::openSync() {
    show(sync, NavRail::Item::Settings);
}

void SpinApp::onUpdate() {
    if (running) {
        const double now = timeNow();
        handleKeys(now);
        if (newTheme) {
            applyTheme();
        }
        if (keepUntil > 0) {
            if (now >= keepUntil) {
                picture.giveUp();
                running = false;
            } else {
                keep->showSeconds((int) std::ceil(keepUntil - now));
            }
        }
        steerVisuals();
        homePlayer.update(*player, view->keepPlaying);
        homePlayer.updateCovers(*player, *covers);
        player->update(now, milkdrop);
        Backdrop::setMusic(view->lavaMusic ? player->getPulse().level() : 0, view->lavaMusic ? player->getPulse().kick() : 0);
        screen->refresh(now);
        backdrop->setVisibility(screen != visuals ? Visibility::Visible : Visibility::Hidden);
        rail->setVisibility(screen != visuals || rail->isFocused() ? Visibility::Visible : Visibility::Hidden);
        logSpeed(now);
    }
    C2DRenderer::onUpdate();
}

bool SpinApp::isSteering() const {
    return screen == visuals && !rail->isFocused();
}

void SpinApp::steerVisuals() {
    const Input::Player &pad = *getInput()->getPlayer(0);
    const float full = isSteering() ? 1.0f / 32767.0f : 0.0f;
    milkdrop.steer(pad.lx.value * full, -pad.ly.value * full, -pad.ry.value * full, pad.rx.value * full);
}

void SpinApp::handleKeys(double now) {
    const Input::Player &pad = *getInput()->getPlayer(0);
    const unsigned int all = pad.keys & ~(unsigned int) Input::Key::Delay;
    const bool steering = isSteering();
    const unsigned int keys = steering ? pad.buttonKeys : all;
    const unsigned int pressed = keys & ~(steering ? oldButtons : oldKeys);
    const unsigned int repeats = keys & (Input::Key::Left | Input::Key::Right | Input::Key::Up | Input::Key::Down |
                                         Input::Key::Fire1 | Input::Key::Fire5 | Input::Key::Fire6);
    unsigned int held = pressed;
    oldKeys = all;
    oldButtons = pad.buttonKeys;
    if (pressed) {
        repeatAt = now + 0.4;
        heldSince = now;
    } else if (repeats && now >= repeatAt) {
        repeatAt = now + (now - heldSince > 2 ? 0.03 : 0.08);
        held = repeats;
    }
    if (volumeChanged && !(keys & Input::Key::Fire1)) {
        volumeChanged = false;
        view->save();
    }
    if (!started || !held) {
        return;
    }
    if (keepUntil > 0) {
        if (pressed & Input::Key::Fire1) {
            picture.confirm();
            keepUntil = 0;
            keep->setVisibility(Visibility::Hidden);
        }
        return;
    }
    if (menu->isOpen()) {
        menu->onKeys(pressed, held);
    } else if (pressed & (Input::Key::Start | Input::Key::Select)) {
        rail->isFocused() ? rail->unfocus() : rail->focus();
    } else if (rail->isFocused()) {
        rail->onKeys(pressed, held);
    } else {
        screen->onKeys(pressed, held);
    }
}

void SpinApp::logSpeed(double now) {
    frames++;
    if (speedStart <= 0 || player->isTesting()) {
        speedStart = now;
        frames = 0;
        player->takeFed();
        return;
    }
    if (now - speedStart >= 15) {
        picture.started();
        printf("Spin: %.1f fps, %.0f audio samples a second to the visuals, song at %.1f s, %d beats\n", frames / (now - speedStart),
               (double) player->takeFed() / (now - speedStart), player->getPosition(), player->getPulse().takeKicks());
        speedStart = now;
        frames = 0;
    }
}
