#include "nav_rail.h"
#include "spin_app.h"

using namespace c2d;

static const float OPEN_WIDTH = 240;

NavRail::NavRail(SpinApp *a) : Rectangle(a->getSize()), app(a), ui(a->getUi()) {
    shade = ui.box(this, Color(0, 0, 0, 160), 0, 0, ui.width, ui.height);
    ui.box(this, theme.glass(), THEME_RAIL_W, ui.height - THEME_BAR_H, ui.width - THEME_RAIL_W, THEME_BAR_H);
    hints = ui.text(this, Small, THEME_DIM, THEME_CONTENT_X, ui.height - THEME_BAR_H / 2.0f,
                    ui.width - THEME_CONTENT_X - THEME_MARGIN, Origin::Left);
    panel = ui.box(this, THEME_PANEL, 0, 0, THEME_RAIL_W, ui.height);
    cursor = ui.box(this, THEME_TILE, 0, 0, OPEN_WIDTH, 52);
    ui.box(cursor, THEME_ACCENT, 0, 0, 4, 52);

    struct Def {
        Item item;
        const char *icon;
        const char *label;
    };
    const Def defs[] = {
            {Item::Visuals,  "video.png",   "Visuals"},
            {Item::Search,   "search.png",  "Search"},
            {Item::Library,  "album.png",   "Library"},
            {Item::Songs,    "audio.png",   "Songs"},
            {Item::Favorites, "heart.png",  "Favorites"},
            {Item::Playlists, "playlist.png", "Playlists"},
            {Item::Files,    "folder.png",  "Files"},
            {Item::Themes,   "themes.png",  "Themes"},
            {Item::Settings, "options.png", "Settings"},
            {Item::About,    "menu.png",    "About"},
            {Item::Exit,     "exit.png",    "Exit"},
    };
    for (int i = 0; i < 11; i++) {
        const float y = i < 10 ? 54.0f + 55.0f * (float) i : ui.height - THEME_BAR_H - 44;
        entries.push_back({defs[i].item, ui.picture(this, defs[i].icon, THEME_RAIL_W / 2.0f, y, 30),
                           ui.text(this, Medium, THEME_SOFT, THEME_RAIL_W + 4, y, 0, Origin::Left), y});
        entries.back().label->show(defs[i].label);
    }
    refreshLook();
}

void NavRail::refreshLook() {
    const auto whenOpen = focused ? Visibility::Visible : Visibility::Hidden;
    panel->setFillColor(focused ? THEME_PANEL : theme.glass());
    panel->setSize((focused ? OPEN_WIDTH : THEME_RAIL_W) * ui.s, ui.height * ui.s);
    shade->setVisibility(whenOpen);
    cursor->setVisibility(whenOpen);
    cursor->setPosition(0, (entries[(size_t) index].y - 26) * ui.s);
    for (size_t i = 0; i < entries.size(); i++) {
        const bool isActive = entries[i].item == active;
        const bool isFocus = focused && (int) i == index;
        entries[i].icon->setFillColor(isFocus ? THEME_TEXT : isActive ? THEME_ACCENT : THEME_DIM);
        entries[i].label->setFillColor(isFocus ? THEME_TEXT : isActive ? THEME_ACCENT : THEME_SOFT);
        entries[i].label->setVisibility(whenOpen);
    }
    hints->setPosition((focused ? OPEN_WIDTH + 24 : THEME_CONTENT_X) * ui.s, (ui.height - THEME_BAR_H / 2.0f) * ui.s);
    hints->show(focused ? "Cross: Open     Circle: Close" : pageHints);
}

void NavRail::setActive(Item item) {
    active = item;
    refreshLook();
}

void NavRail::setHints(const std::string &text) {
    pageHints = text;
    if (!focused) {
        hints->show(text);
    }
}

void NavRail::focus() {
    focused = true;
    for (size_t i = 0; i < entries.size(); i++) {
        if (entries[i].item == active) {
            index = (int) i;
        }
    }
    refreshLook();
}

void NavRail::unfocus() {
    focused = false;
    refreshLook();
}

void NavRail::onKeys(unsigned int pressed, unsigned int held) {
    const int count = (int) entries.size();
    if (held & Input::Key::Up) {
        index = (index - 1 + count) % count;
        refreshLook();
    } else if (held & Input::Key::Down) {
        index = (index + 1) % count;
        refreshLook();
    } else if (pressed & Input::Key::Fire1) {
        const Item item = entries[(size_t) index].item;
        unfocus();
        app->openItem(item);
    } else if (pressed & (Input::Key::Fire2 | Input::Key::Right)) {
        unfocus();
    }
}
