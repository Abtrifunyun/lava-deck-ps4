#include "picture_size.h"
#include "save_file.h"
#include "network.h"

#include <cstdio>
#include <fstream>

extern "C" {
int ps4kit_output_takes_4k(void);
void ps4kit_set_4k(int on);
}

void PictureSize::start() {
    {
        std::ifstream in(file);
        for (std::string line; std::getline(in, line);) {
            if (line.rfind("size=", 0) == 0) {
                wanted = line.compare(5, 4, "2160") == 0;
            } else if (line.rfind("state=", 0) == 0) {
                state = line.compare(6, 6, "trying") == 0 ? State::Trying
                                                          : line.compare(6, 4, "kept") == 0 ? State::Kept : State::New;
            } else if (line == "check=running") {
                checking = true;
            } else if (line == "boot=running") {
                booting = true;
            }
        }
    }
    if (isProMode()) {
        if (checking) {
            printf("Picture: the 4K check did not finish on the last start, left out of this one\n");
            checking = false;
            save();
        } else {
            checking = true;
            save();
            offered = ps4kit_output_takes_4k() != 0;
            checking = false;
            save();
        }
    }
    if (wanted && state == State::Kept && booting) {
        printf("Picture: the last 4K start did not get going, back to 1080p\n");
        state = State::Trying;
    }
    booting = false;
    if (wanted && state == State::Trying) {
        failed = true;
        wanted = false;
        state = State::New;
        save();
    }
    active = wanted && offered;
    if (active && state != State::Kept) {
        state = State::Trying;
    }
    if (active) {
        booting = true;
        save();
    }
    ps4kit_set_4k(active ? 1 : 0);
    printf("Picture: %ix%i, 4K %s%s\n", width(), height(), offered ? "can be chosen" : "is not on offer",
           failed ? ", the last 4K start was not confirmed" : "");
}

void PictureSize::save() const {
    const std::string part = file + ".part";
    {
        std::ofstream out(part, std::ios::trunc);
        out << "size=" << (wanted ? "2160" : "1080") << "\n"
            << "state=" << (state == State::Trying ? "trying" : state == State::Kept ? "kept" : "new") << "\n";
        if (checking) {
            out << "check=running\n";
        }
        if (booting) {
            out << "boot=running\n";
        }
        out.flush();
        if (!out) {
            printf("Picture: could not save the choice\n");
            return;
        }
    }
    replaceFile(part, file);
}

void PictureSize::confirm() {
    state = State::Kept;
    save();
    printf("Picture: 4K kept\n");
}

void PictureSize::started() {
    if (booting) {
        booting = false;
        save();
    }
}

void PictureSize::giveUp() {
    wanted = false;
    state = State::New;
    save();
    printf("Picture: 4K not confirmed, 1080p from the next start\n");
}

void PictureSize::toggle() {
    if (!offered) {
        return;
    }
    failed = false;
    wanted = !wanted;
    state = wanted == active && active ? State::Kept : State::New;
    save();
}

std::string PictureSize::text() const {
    if (!offered) {
        return "1080p";
    }
    if (failed && !wanted) {
        return "1080p, 4K was not kept";
    }
    if (wanted == active) {
        return active ? "4K" : "1080p";
    }
    return wanted ? "4K after a restart" : "1080p after a restart";
}
