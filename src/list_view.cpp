#include "list_view.h"

using namespace c2d;

static const float ROW_H = 56;

ListView::ListView(const Ui &u, Covers &covers, float w, float height)
        : Rectangle(Vector2f{w * u.s, height * u.s}), ui(u), width(w) {
    const int count = (int) (height / ROW_H);
    rowHeight = height / (float) count;
    highlight = new Highlight(ui, width, rowHeight);
    ListView::add(highlight);
    for (int i = 0; i < count; i++) {
        Row row{};
        row.view = new Rectangle(Vector2f{width * ui.s, rowHeight * ui.s});
        row.view->setPosition(0, rowHeight * (float) i * ui.s);
        ListView::add(row.view);
        ui.box(row.view, theme.ink(14), 0, rowHeight - 1, width, 1);
        row.marker = ui.box(row.view, THEME_ACCENT, 18, rowHeight / 2 - 5, 10, 10);
        const char *names[3] = {"folder.png", "artist.png", "album.png"};
        for (int kind = 0; kind < 3; kind++) {
            row.icons[kind] = ui.picture(row.view, names[kind], 23, rowHeight / 2, 18);
        }
        row.cover = new CoverView(ui, covers, 14, (rowHeight - THEME_THUMB) / 2, THEME_THUMB, false);
        row.view->add(row.cover);
        row.title = ui.text(row.view, Medium, THEME_TEXT, 46, rowHeight * 0.34f, width - 70, Origin::Left);
        row.info = ui.text(row.view, Small, THEME_DIM, 46, rowHeight * 0.74f, width - 70, Origin::Left);
        row.heartBox = ui.box(row.view, THEME_ACCENT, width - 54, rowHeight / 2 - 20, 40, 40);
        row.heart = ui.picture(row.view, "heart.png", width - 34, rowHeight / 2, 18);
        row.heartLine = ui.picture(row.view, "heart_line.png", width - 34, rowHeight / 2, 18);
        rows.push_back(row);
    }
    scrollBar = new ScrollBar(ui, 4, height);
    scrollBar->setPosition((width + 10) * ui.s, 0);
    ListView::add(scrollBar);
}

void ListView::setFocus(bool onList, bool onHeart) {
    heartFocus = onHeart;
    highlight->setActive(onList);
}

void ListView::show(int index, int count, bool animate, const std::function<Entry(int)> &entryAt) {
    const int size = pageSize();
    const int nextPage = count > 0 ? index / size : -1;
    for (int i = 0; i < size; i++) {
        Row &row = rows[(size_t) i];
        const int at = nextPage * size + i;
        const bool used = count > 0 && at < count;
        row.view->setVisibility(used ? Visibility::Visible : Visibility::Hidden);
        if (!used) {
            continue;
        }
        const Entry entry = entryAt(at);
        const bool pictured = !entry.cover.empty();
        const bool plain = entry.icon == Icon::None && !pictured;
        const float x = pictured ? 14 + THEME_THUMB + 16 : 46;
        row.cover->setVisibility(pictured ? Visibility::Visible : Visibility::Hidden);
        row.cover->setPlaying(entry.playing);
        row.cover->show(entry.cover);
        const bool chosen = at == index, empty = !entry.favorite && entry.canFavorite && chosen;
        for (Label *label: {row.title, row.info}) {
            label->setPosition(x * ui.s, label->getPosition().y);
            label->setLimit((width - x - (entry.favorite || empty ? 66 : 24)) * ui.s);
        }
        row.marker->setVisibility(entry.playing && plain ? Visibility::Visible : Visibility::Hidden);
        for (int kind = 0; kind < 3; kind++) {
            const bool shown = !pictured && (int) entry.icon == kind + 1;
            row.icons[kind]->setVisibility(shown ? Visibility::Visible : Visibility::Hidden);
            row.icons[kind]->setFillColor(entry.playing ? THEME_ACCENT : THEME_DIM);
        }
        row.title->setFillColor(entry.playing ? THEME_ACCENT : THEME_TEXT);
        row.title->show(entry.title);
        row.heartBox->setVisibility(heartFocus && chosen ? Visibility::Visible : Visibility::Hidden);
        row.heart->setVisibility(entry.favorite ? Visibility::Visible : Visibility::Hidden);
        row.heart->setFillColor(heartFocus && chosen ? THEME_BG : THEME_ACCENT);
        row.heartLine->setVisibility(empty ? Visibility::Visible : Visibility::Hidden);
        row.heartLine->setFillColor(heartFocus && chosen ? THEME_BG : THEME_DIM);
        row.info->show(entry.info);
    }
    highlight->setVisibility(count > 0 ? Visibility::Visible : Visibility::Hidden);
    if (count > 0) {
        highlight->moveTo(rowHeight * (float) (index % size) * ui.s, animate && nextPage == page);
    }
    scrollBar->setRange(index, count, size);
    page = nextPage;
}
