#include "sort_panel.h"

using namespace c2d;

static const float WIDTH = THEME_SIDE_W + THEME_MARGIN + 14;
static const float TOP = THEME_HEADER_H;
static const float ROW_H = 52;

SortPanel::SortPanel(const Ui &u) : Rectangle(Vector2f{WIDTH * u.s, (u.height - THEME_BAR_H) * u.s}), ui(u) {
    SortPanel::setPosition((ui.width - WIDTH) * ui.s, 0);
    ui.box(this, THEME_PANEL, 0, 0, WIDTH, ui.height - THEME_BAR_H);
    ui.text(this, Medium, THEME_ACCENT, 24, 14)->show("SORT BY");
    ui.text(this, Small, THEME_DIM, 24, 46, WIDTH - 48)->show("Choose one. Choose it again to reverse it.");
    cursor = ui.box(this, THEME_TILE, 0, TOP, WIDTH, ROW_H);
    ui.box(cursor, THEME_ACCENT, 0, 0, 4, ROW_H);
    for (int i = 0; i < ROWS; i++) {
        const float y = TOP + ROW_H * (float) i + ROW_H / 2;
        labels[i] = ui.text(this, Medium, THEME_SOFT, 24, y, 0, Origin::Left);
        directions[i] = ui.text(this, Small, THEME_ACCENT, WIDTH - 24, y, 0, Origin::Right);
    }
    SortPanel::setVisibility(Visibility::Hidden);
}

void SortPanel::open(ListKind kind, const SortChoice &current) {
    options = sortOptions(kind);
    chosen = current;
    index = 0;
    for (size_t i = 0; i < options.size(); i++) {
        if (options[i].field == current.field) {
            index = (int) i;
        }
    }
    opened = true;
    refreshLook();
    setVisibility(Visibility::Visible);
}

void SortPanel::close() {
    opened = false;
    setVisibility(Visibility::Hidden);
}

void SortPanel::refreshLook() {
    cursor->setPosition(0, (TOP + ROW_H * (float) index) * ui.s);
    for (int i = 0; i < ROWS; i++) {
        const bool used = i < (int) options.size();
        const bool current = used && options[(size_t) i].field == chosen.field;
        labels[i]->setVisibility(used ? Visibility::Visible : Visibility::Hidden);
        directions[i]->setVisibility(current ? Visibility::Visible : Visibility::Hidden);
        if (used) {
            labels[i]->setFillColor(current ? THEME_ACCENT : i == index ? THEME_TEXT : THEME_SOFT);
            labels[i]->show(options[(size_t) i].label);
        }
        if (current) {
            directions[i]->show(directionText(chosen.field, chosen.reversed));
        }
    }
}

bool SortPanel::onKeys(unsigned int pressed, unsigned int held, SortChoice &choice) {
    const int count = (int) options.size();
    bool changed = false;
    if (held & Input::Key::Up) {
        index = (index - 1 + count) % count;
    } else if (held & Input::Key::Down) {
        index = (index + 1) % count;
    } else if (pressed & Input::Key::Fire1) {
        const SortField field = options[(size_t) index].field;
        chosen = {field, field == chosen.field ? !chosen.reversed : false};
        choice = chosen;
        changed = true;
    } else if (pressed & (Input::Key::Fire2 | Input::Key::Left | Input::Key::Right)) {
        close();
        return false;
    }
    refreshLook();
    return changed;
}
