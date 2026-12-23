#include "playlist_menu.h"
#include "spin_app.h"

#include <algorithm>

using namespace c2d;

static const float WIDTH = THEME_SIDE_W + THEME_MARGIN + 14;
static const float TOP = THEME_HEADER_H;
static const float ROW_H = 52;

PlaylistMenu::PlaylistMenu(SpinApp *a) : Rectangle(a->getSize()), app(a), ui(a->getUi()) {
    ui.box(this, Color(0, 0, 0, 120), 0, 0, ui.width, ui.height);
    auto *panel = ui.box(this, THEME_PANEL, ui.width - WIDTH, 0, WIDTH, ui.height - THEME_BAR_H);
    title = ui.text(panel, Medium, THEME_ACCENT, 24, 14, WIDTH - 48);
    about = ui.text(panel, Small, THEME_DIM, 24, 46, WIDTH - 48);
    name = ui.text(panel, Big, THEME_TEXT, 24, 76, WIDTH - 48);
    cursor = ui.box(panel, THEME_TILE, 0, TOP, WIDTH, ROW_H);
    ui.box(cursor, THEME_ACCENT, 0, 0, 4, ROW_H);
    for (int i = 0; i < ROWS; i++) {
        const float y = TOP + ROW_H * (float) i + ROW_H / 2;
        labels[i] = ui.text(panel, Medium, THEME_SOFT, 24, y, WIDTH - 90, Origin::Left);
        frames[i] = ui.box(panel, theme.ink(40), WIDTH - 48, y - 11, 22, 22);
        ticks[i] = ui.box(panel, THEME_ACCENT, WIDTH - 43, y - 6, 12, 12);
    }
    keyboard = new Keyboard(ui, THEME_SIDE_W, "Save");
    keyboard->setPosition(21 * ui.s, TOP * ui.s);
    panel->add(keyboard);
    PlaylistMenu::setVisibility(Visibility::Hidden);
}

void PlaylistMenu::open(State next) {
    if (state == State::Closed) {
        pageHints = app->getRail()->getHints();
    }
    state = next;
    index = 0;
    setVisibility(Visibility::Visible);
    refreshLook();
}

void PlaylistMenu::close() {
    state = State::Closed;
    setVisibility(Visibility::Hidden);
    app->getRail()->setHints(pageHints);
}

void PlaylistMenu::chooseFor(const std::string &path) {
    if (path.empty()) {
        return;
    }
    song = path;
    list = -1;
    if (app->getPlaylists().all().empty()) {
        askName();
        return;
    }
    open(State::Choose);
    index = 1;
    refreshLook();
}

void PlaylistMenu::optionsFor(int which) {
    song.clear();
    list = which;
    open(State::Options);
}

void PlaylistMenu::newList() {
    song.clear();
    list = -1;
    askName();
}

void PlaylistMenu::askName() {
    typed = list >= 0 ? app->getPlaylists().all()[(size_t) list].name : "";
    keyboard->home();
    open(State::Name);
}

int PlaylistMenu::count() const {
    return state == State::Choose ? (int) app->getPlaylists().all().size() + 1 : 2;
}

void PlaylistMenu::refreshLook() {
    const auto &lists = app->getPlaylists().all();
    const Player &player = app->getPlayer();
    const bool naming = state == State::Name;
    const int known = song.empty() ? -1 : player.findSong(song);
    const std::string songTitle = known >= 0 ? player.getSongs()[(size_t) known].title : TrackFinder::titleFromPath(song);
    const std::string listName = list >= 0 ? lists[(size_t) list].name : "";
    title->show(naming ? (list >= 0 ? "RENAME PLAYLIST" : "NEW PLAYLIST") : state == State::Choose ? "PLAYLISTS" : "PLAYLIST");
    about->show(state == State::Choose || (naming && !song.empty()) ? songTitle
                : state == State::Delete ? "The songs themselves are not deleted." : naming ? listName : "");
    name->show(naming ? typed + "_" : state == State::Choose ? "" : listName);
    keyboard->setVisibility(naming ? Visibility::Visible : Visibility::Hidden);
    cursor->setVisibility(naming ? Visibility::Hidden : Visibility::Visible);

    const int total = naming ? 0 : count(), first = std::max(0, std::min(index - ROWS / 2, total - ROWS));
    cursor->setPosition(0, (TOP + ROW_H * (float) (index - first)) * ui.s);
    for (int i = 0; i < ROWS; i++) {
        const int at = first + i;
        const bool used = at < total, tickable = used && state == State::Choose && at > 0;
        labels[i]->setVisibility(used ? Visibility::Visible : Visibility::Hidden);
        frames[i]->setVisibility(tickable ? Visibility::Visible : Visibility::Hidden);
        ticks[i]->setVisibility(tickable && app->getPlaylists().has(at - 1, song) ? Visibility::Visible : Visibility::Hidden);
        if (used) {
            labels[i]->setFillColor(at == index ? THEME_TEXT : THEME_SOFT);
            labels[i]->show(state == State::Choose ? (at == 0 ? "New playlist" : lists[(size_t) at - 1].name)
                            : state == State::Options ? (at == 0 ? "Rename" : "Delete")
                                                      : (at == 0 ? "Keep it" : "Delete it"));
        }
    }
    app->getRail()->setHints(naming ? "Cross: Type     Square: Delete     Triangle: Space     Circle: Cancel"
                             : state == State::Choose ? "Cross: Add or remove     Circle: Close" : "Cross: Choose     Circle: Close");
}

void PlaylistMenu::saveName() {
    Playlists &lists = app->getPlaylists();
    if (list >= 0) {
        if (lists.rename(list, typed)) {
            close();
            return;
        }
    } else {
        const int made = lists.create(typed);
        if (made >= 0) {
            if (song.empty()) {
                close();
            } else {
                lists.toggle(made, song);
                open(State::Choose);
                index = made + 1;
                refreshLook();
            }
            return;
        }
    }
    about->show(Playlists::cleanName(typed).empty() ? "Type a name first." : "That name is taken.");
}

void PlaylistMenu::activate() {
    if (state == State::Choose) {
        if (index == 0) {
            askName();
        } else {
            app->getPlaylists().toggle(index - 1, song);
            refreshLook();
        }
    } else if (state == State::Options) {
        if (index == 0) {
            askName();
        } else {
            open(State::Delete);
        }
    } else {
        if (index == 1) {
            app->getPlaylists().remove(list);
        }
        close();
    }
}

void PlaylistMenu::onKeys(unsigned int pressed, unsigned int held) {
    if (state == State::Name) {
        if (pressed & Input::Key::Fire2) {
            if (!song.empty() && !app->getPlaylists().all().empty()) {
                open(State::Choose);
            } else {
                close();
            }
        } else if (held & (Input::Key::Up | Input::Key::Down | Input::Key::Left | Input::Key::Right)) {
            keyboard->move(held);
        } else {
            bool done = false;
            if (keyboard->type(pressed, held, typed, done)) {
                refreshLook();
            } else if (done) {
                saveName();
            }
        }
        return;
    }
    if (held & Input::Key::Up) {
        index = (index - 1 + count()) % count();
        refreshLook();
    } else if (held & Input::Key::Down) {
        index = (index + 1) % count();
        refreshLook();
    } else if (pressed & Input::Key::Fire1) {
        activate();
    } else if (pressed & (Input::Key::Fire2 | Input::Key::Fire4 | Input::Key::Left)) {
        close();
    }
}
