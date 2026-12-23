#include "about_page.h"
#include "network.h"
#include "spin_app.h"

using namespace c2d;

AboutPage::AboutPage(SpinApp *a) : Page(a, "LAVA DECK", "About") {
    setHeader("LAVA DECK", "About", "Version " + std::to_string(__VERSION_MAJOR__) + "." + std::to_string(__VERSION_MINOR__) +
                                    (isProMode() ? "   |   PS4 Pro mode" : ""));
    const float top = THEME_HEADER_H + 10;
    ui.picture(this, "app.png", THEME_CONTENT_X + 100, top + 100, 200);
    const float x = THEME_CONTENT_X + 240;
    ui.text(this, Big, THEME_TEXT, x, top)->show("Lava Deck");
    auto *body = ui.text(this, Medium, THEME_SOFT, x, top + 40);
    body->setSizeMax((ui.width - x - 60) * ui.s, (ui.height - top - 100) * ui.s);
    body->setOverflow(Text::NewLine);
    body->setString("A music player for the PS4, and the music sibling of Late Fee.\n\n"
                    "The visuals are MilkDrop, created by Ryan Geiss, through projectM.\n"
                    "Each visual is credited by name while it plays.\n\n"
                    "Music plays through mpv and FFmpeg.\n"
                    "Music outside the app plays through Shell Companion (Breezyslasher).\n"
                    "Missing covers come from MusicBrainz and the Cover Art Archive.\n"
                    "Graphics run on Mesa with ps4-kit. Interface by libcross2d and pPlay (Cpasjuste).\n"
                    "Font: Inter.\n\n"
                    "Free software, GPL-3.0.");
}

void AboutPage::open() {
    app->getRail()->setHints("Circle: Back     Left: Menu");
}

void AboutPage::onKeys(unsigned int pressed, unsigned int) {
    if (pressed & Input::Key::Fire2) {
        app->openList();
    } else if (pressed & Input::Key::Left) {
        app->getRail()->focus();
    }
}
