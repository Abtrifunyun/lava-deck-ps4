#include "themes_page.h"
#include "backdrop.h"
#include "network.h"
#include "spin_app.h"

#include <algorithm>

using namespace c2d;

static const float LIST_W = 420;
static const float SIDE_X = THEME_CONTENT_X + LIST_W + 40;
static const float PICTURE_W = 640;
static const float PICTURE_H = 360;
static const float QR_SIZE = 200;

namespace {
    class LivePreview : public RectangleShape {
    public:
        LivePreview(const FloatRect &onScreen, const Vector2f &screen)
                : RectangleShape(Vector2f{onScreen.width, onScreen.height}), area(onScreen), screen(screen) {
            LivePreview::setFillColor(Color::Transparent);
        }

        Theme look;

    protected:
        void onDraw(Transform &transform, bool draw) override {
            RectangleShape::onDraw(transform, draw);
            if (draw) {
                Backdrop::paint(look, area, screen, 0);
            }
        }

    private:
        FloatRect area;
        Vector2f screen;
    };
}

ThemesPage::ThemesPage(SpinApp *a) : Page(a, "THEMES", " ") {
    list = new ListView(ui, app->getCovers(), LIST_W, ui.height - THEME_HEADER_H - THEME_BAR_H - 6);
    list->setPosition(THEME_CONTENT_X * ui.s, THEME_HEADER_H * ui.s);
    ThemesPage::add(list);

    details = new Rectangle(Vector2f{PICTURE_W * ui.s, 520 * ui.s});
    details->setPosition(SIDE_X * ui.s, THEME_HEADER_H * ui.s);
    ThemesPage::add(details);
    ui.box(details, THEME_TILE, -2, -2, PICTURE_W + 4, PICTURE_H + 4);
    live = new LivePreview({SIDE_X * ui.s, THEME_HEADER_H * ui.s, PICTURE_W * ui.s, PICTURE_H * ui.s},
                           {ui.width * ui.s, ui.height * ui.s});
    details->add(live);
    card = new Rectangle(Vector2f{300 * ui.s, 96 * ui.s});
    card->setPosition(24 * ui.s, (PICTURE_H - 120) * ui.s);
    details->add(card);
    cardBox = ui.box(card, THEME_PANEL, 0, 0, 300, 96);
    cardTitle = ui.text(card, Medium, THEME_TEXT, 16, 12, 268);
    cardText = ui.text(card, Small, THEME_SOFT, 16, 38, 268);
    cardTrack = ui.box(card, THEME_TILE, 16, 64, 160, 4);
    cardFill = ui.box(card, THEME_ACCENT, 16, 64, 70, 4);
    for (int i = 0; i < 3; i++) {
        cardKeys[i] = ui.box(card, THEME_TILE, 196 + 30 * (float) i, 54, 24, 24);
    }
    state = ui.text(details, Medium, THEME_ACCENT, 0, PICTURE_H + 20, PICTURE_W);
    about = ui.text(details, Medium, THEME_SOFT, 0, PICTURE_H + 50, PICTURE_W);
    about->setLines(4);

    offer = new Rectangle(Vector2f{PICTURE_W * ui.s, 520 * ui.s});
    offer->setPosition(SIDE_X * ui.s, THEME_HEADER_H * ui.s);
    offer->setVisibility(Visibility::Hidden);
    ThemesPage::add(offer);
    buildOffer();
}

void ThemesPage::buildOffer() {
    const std::string &link = app->getThemes().getSupportLink();
    ui.box(offer, THEME_PANEL, 0, 0, PICTURE_W, 500);
    ui.box(offer, THEME_ACCENT, 0, 0, PICTURE_W, 4);
    ui.text(offer, Big, THEME_TEXT, 28, 26)->show("Supporter themes");
    ui.text(offer, Small, THEME_SOFT, 28, 60, PICTURE_W - 56)
            ->show("Lava Deck is free. These are a thank-you for helping it along.");
    if (link.empty()) {
        ui.text(offer, Medium, THEME_SOFT, 28, 120, PICTURE_W - 56)->show("The support page isn't open yet.");
        ui.text(offer, Small, THEME_DIM, 28, 150, PICTURE_W - 56)->show("How to get these themes will be shown here.");
        return;
    }
    ui.box(offer, Color::White, 28, 104, QR_SIZE, QR_SIZE);
    auto *code = ui.picture(offer, "support-qr.png", 28 + QR_SIZE / 2, 104 + QR_SIZE / 2, QR_SIZE - 12);
    code->setFilter(Texture::Filter::Point);
    const auto start = link.find("://");
    ui.text(offer, Small, THEME_ACCENT, 28, 104 + QR_SIZE + 14, PICTURE_W - 56)
            ->show(start == std::string::npos ? link : link.substr(start + 3));
    const char *steps[4][2] = {
            {"Scan this with your phone", "Or type in the web address under it."},
            {"Tip what you like", "Once, or every month. Then download the zip file."},
            {"Send the zip to the PS4 over Wi-Fi", "Use any FTP app. No need to unzip it first."},
            {"Wait here a moment", "The themes show up by themselves."},
    };
    const float x = 28 + QR_SIZE + 28;
    for (int i = 0; i < 4; i++) {
        const float y = 104 + 54 * (float) i;
        ui.text(offer, Big, THEME_ACCENT, x, y)->show(std::to_string(i + 1));
        ui.text(offer, Medium, THEME_TEXT, x + 28, y + 2, PICTURE_W - x - 48)->show(steps[i][0]);
        ui.text(offer, Small, THEME_DIM, x + 28, y + 27, PICTURE_W - x - 48)->show(steps[i][1]);
    }
    const std::string address = localAddress();
    const std::string rows[4][2] = {{"Address", address.empty() ? "Your PS4's IP address" : address}, {"Port", "2121"},
                                    {"Folder", app->getThemes().getFolder()}, {"Sign-in", "None"}};
    ui.box(offer, THEME_TILE, 28, 350, PICTURE_W - 56, 76);
    for (int i = 0; i < 4; i++) {
        const float left = 44 + (i % 2 == 0 ? 0.0f : 250.0f), y = 362 + 28 * (float) (i / 2);
        ui.text(offer, Small, THEME_DIM, left, y)->show(rows[i][0]);
        ui.text(offer, Medium, THEME_TEXT, left + 66, y - 3, 250)->show(rows[i][1]);
    }
    ui.text(offer, Small, THEME_DIM, 28, 440, PICTURE_W - 56)
            ->show("Turn on GoldHEN's FTP server first. Or put the zip on a USB drive and plug it in.");
    ui.text(offer, Small, THEME_SOFT, 28, 466, PICTURE_W - 56)
            ->show("The themes are yours to keep, even if a monthly tip ends.");
}

const Themes::Item &ThemesPage::chosen() const {
    return app->getThemes().getItems()[(size_t) index];
}

void ThemesPage::open() {
    offering = failed = false;
    nextLook = 0;
    app->getThemes().scan();
    added = app->getThemes().takeNew();
    if (added > 0) {
        app->getCovers().forget("theme|");
    }
    selectTheme(theme.id);
}

void ThemesPage::selectTheme(const std::string &id) {
    const auto &items = app->getThemes().getItems();
    for (size_t i = 0; i < items.size(); i++) {
        if (items[i].theme.id == id) {
            index = (int) i;
        }
    }
    select(index, false);
}

void ThemesPage::refresh(double now) {
    if (now >= nextLook) {
        nextLook = now + 2;
        if (app->getThemes().changed()) {
            const std::string kept = app->getThemes().getItems().empty() ? "" : chosen().theme.id;
            const size_t before = owned();
            app->getThemes().scan();
            const int unpacked = app->getThemes().takeNew();
            if (unpacked > 0) {
                app->getCovers().forget("theme|");
            }
            added = std::max(unpacked, (int) owned() - (int) before);
            offering = offering && added <= 0;
            selectTheme(kept);
        }
    }
}

size_t ThemesPage::owned() const {
    const auto &items = app->getThemes().getItems();
    return (size_t) std::count_if(items.begin(), items.end(), [](const Themes::Item &item) {
        return item.place == Themes::Place::Installed || item.place == Themes::Place::Usb;
    });
}

void ThemesPage::showLive(const Theme &look) {
    const bool moving = !look.motion.empty() && look.strength > 0;
    ((LivePreview *) live)->look = look;
    live->setVisibility(moving ? Visibility::Visible : Visibility::Hidden);
    card->setVisibility(moving ? Visibility::Visible : Visibility::Hidden);
    if (picture) {
        picture->setVisibility(moving ? Visibility::Hidden : Visibility::Visible);
    }
    cardBox->setFillColor(look.glass());
    cardTitle->setFillColor(look.text);
    cardTitle->show(look.name);
    cardText->setFillColor(look.soft);
    cardText->show("Now playing on Lava Deck");
    cardTrack->setFillColor(look.tile);
    cardFill->setFillColor(look.accent);
    for (int i = 0; i < 3; i++) {
        cardKeys[i]->setFillColor(i == 1 ? look.accent : look.tile);
    }
}

void ThemesPage::showPicture(const std::string &file) {
    if (file == pictureFile) {
        return;
    }
    pictureFile = file;
    delete picture;
    picture = new C2DTexture(file);
    const Vector2i pixels = picture->getTextureSize();
    if (pixels.x <= 0 || pixels.y <= 0) {
        delete picture;
        picture = nullptr;
        return;
    }
    picture->setScale(PICTURE_W * ui.s / (float) pixels.x, PICTURE_H * ui.s / (float) pixels.y);
    details->add(picture);
}

void ThemesPage::select(int i, bool animate) {
    const auto &items = app->getThemes().getItems();
    if (items.empty()) {
        list->show(0, 0, false, nullptr);
        setHeader("THEMES", "No themes found", "");
        return;
    }
    index = std::max(0, std::min(i, (int) items.size() - 1));
    const auto describe = [&](const Themes::Item &item) -> std::string {
        if (item.theme.id == theme.id && item.place != Themes::Place::Usb) {
            return "In use";
        }
        switch (item.place) {
            case Themes::Place::Free:
                return "Free";
            case Themes::Place::Installed:
                return "Yours";
            case Themes::Place::Usb:
                return "On your USB drive";
            default:
                return "Supporter theme";
        }
    };
    list->show(index, (int) items.size(), animate, [&](int at) {
        const Themes::Item &item = items[(size_t) at];
        ListView::Entry entry;
        entry.title = item.theme.name;
        entry.info = describe(item);
        entry.playing = item.theme.id == theme.id;
        entry.cover = {"theme|" + item.folder, "", item.folder + "/icon.png", false};
        return entry;
    });
    const Themes::Item &item = items[(size_t) index];
    const bool locked = item.place == Themes::Place::Locked, usb = item.place == Themes::Place::Usb;
    setHeader("THEMES   " + std::to_string(index + 1) + " / " + std::to_string(items.size()), item.theme.name,
              added > 0 ? std::to_string(added) + (added == 1 ? " new theme added" : " new themes added") : describe(item));
    showPicture(item.folder + "/preview.jpg");
    showLive(item.theme);
    state->show(failed ? "Couldn't copy it from the USB drive. Try again."
                       : locked ? "Press Cross to see how to get it"
                                : usb ? "Press Cross to copy it to the PS4 and use it"
                                      : item.theme.id == theme.id ? "You're using this one" : "Press Cross to use it");
    about->show(item.theme.about);
    details->setVisibility(offering ? Visibility::Hidden : Visibility::Visible);
    offer->setVisibility(offering ? Visibility::Visible : Visibility::Hidden);
    const std::string cross = offering ? "" : locked ? "Cross: How to get it     "
                                                     : usb ? "Cross: Copy and use     "
                                                           : item.theme.id == theme.id ? "" : "Cross: Use     ";
    app->getRail()->setHints(cross + (offering ? "Circle: Close     " : "Circle: Back     ") + "Left: Menu");
}

void ThemesPage::activate() {
    const Themes::Item item = chosen();
    if (item.place == Themes::Place::Locked) {
        offering = !offering;
    } else if (item.place == Themes::Place::Usb) {
        failed = !app->getThemes().install(item.theme.id);
        if (!failed) {
            app->getCovers().forget("theme|");
            app->useTheme(item.theme.id);
        }
    } else if (item.theme.id != theme.id) {
        app->useTheme(item.theme.id);
    }
    selectTheme(item.theme.id);
}

void ThemesPage::onKeys(unsigned int pressed, unsigned int held) {
    const bool any = !app->getThemes().getItems().empty();
    if (held & (Input::Key::Up | Input::Key::Down)) {
        offering = failed = false;
        added = 0;
        select(index + (held & Input::Key::Up ? -1 : 1), true);
    } else if (pressed & Input::Key::Left) {
        app->getRail()->focus();
    } else if (any && (pressed & Input::Key::Fire1)) {
        activate();
    } else if (offering && (pressed & Input::Key::Fire2)) {
        offering = false;
        select(index, false);
    } else if (pressed & Input::Key::Fire2) {
        app->openList();
    }
}
