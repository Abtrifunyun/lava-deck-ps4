#include "sorting.h"
#include "save_file.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>

const std::vector<SortOption> &sortOptions(ListKind kind) {
    static const std::vector<SortOption> lists[(int) ListKind::Count] = {
            {{SortField::Name, "Name"}, {SortField::Added, "Recently added"}},
            {{SortField::Year, "Year"}, {SortField::Name, "Name"}, {SortField::Added, "Recently added"}},
            {{SortField::Artist, "Artist"}, {SortField::Year, "Year"}, {SortField::Name, "Name"},
             {SortField::Added, "Recently added"}},
            {{SortField::Name, "Name"}, {SortField::Added, "Recently added"}},
            {{SortField::Track, "Track order"}, {SortField::Title, "Title"}, {SortField::Artist, "Artist"},
             {SortField::Added, "Recently added"}},
            {{SortField::Track, "File order"}, {SortField::Title, "Title"}, {SortField::Artist, "Artist"},
             {SortField::Album, "Album"}, {SortField::Added, "Recently added"}},
            {{SortField::Track, "Album order"}, {SortField::Title, "Title"}, {SortField::Artist, "Artist"},
             {SortField::Album, "Album"}, {SortField::Added, "Recently added"}},
            {{SortField::Liked, "Recently favorited"}, {SortField::Title, "Title"}, {SortField::Artist, "Artist"},
             {SortField::Album, "Album"}},
    };
    return lists[(int) kind];
}

std::string directionText(SortField field, bool reversed) {
    switch (field) {
        case SortField::Year:
            return reversed ? "Newest first" : "Oldest first";
        case SortField::Added:
        case SortField::Liked:
            return reversed ? "Oldest first" : "Newest first";
        case SortField::Track:
            return reversed ? "Reversed" : "In order";
        default:
            return reversed ? "Z to A" : "A to Z";
    }
}

std::string sortText(ListKind kind, const SortChoice &choice) {
    std::string label;
    for (const SortOption &option: sortOptions(kind)) {
        if (option.field == choice.field) {
            label = option.label;
        }
    }
    std::string direction = directionText(choice.field, choice.reversed);
    if (!label.empty()) {
        label[0] = (char) std::tolower((unsigned char) label[0]);
    }
    if (choice.field == SortField::Year || choice.field == SortField::Added || choice.field == SortField::Liked) {
        direction[0] = (char) std::tolower((unsigned char) direction[0]);
    }
    if (choice.field == SortField::Track) {
        return "Sorted by " + label + (choice.reversed ? ", reversed" : "");
    }
    return "Sorted by " + label + ", " + direction;
}

ViewSettings::ViewSettings(const std::string &file) : path(file) {
    for (int kind = 0; kind < (int) ListKind::Count; kind++) {
        sorts[kind].field = sortOptions((ListKind) kind).front().field;
    }
}

void ViewSettings::load() {
    std::ifstream in(path);
    for (std::string line; std::getline(in, line);) {
        const auto equals = line.find('=');
        if (equals == std::string::npos) {
            continue;
        }
        const std::string key = line.substr(0, equals);
        const int value = atoi(line.c_str() + equals + 1);
        if (key == "view" && value >= 0 && value <= 2) {
            view = value;
        } else if (key == "favorites") {
            favoritesOnly = value == 1;
        } else if (key == "volume" && value >= 0 && value <= 100) {
            volume = value;
        } else if (key == "theme") {
            theme = line.substr(equals + 1);
        } else if (key == "shuffle") {
            shuffled = value == 1;
        } else if (key == "lavamusic") {
            lavaMusic = value == 1;
        } else if (key == "keepplaying") {
            keepPlaying = value == 1;
        } else if (key == "eq" && value >= 0 && value < 32) {
            eq = value;
        } else if (key == "leveling") {
            leveling = value == 1;
        } else if (key.rfind("sort", 0) == 0) {
            const int kind = atoi(key.c_str() + 4);
            if (kind < 0 || kind >= (int) ListKind::Count || key.size() != 5) {
                continue;
            }
            for (const SortOption &option: sortOptions((ListKind) kind)) {
                if ((int) option.field == value / 2) {
                    sorts[kind] = {option.field, value % 2 == 1};
                }
            }
        }
    }
}

void ViewSettings::save() const {
    const std::string part = path + ".part";
    {
        std::ofstream out(part, std::ios::trunc);
        out << "view=" << view << "\n" << "favorites=" << (favoritesOnly ? 1 : 0) << "\n"
            << "shuffle=" << (shuffled ? 1 : 0) << "\n" << "theme=" << theme << "\n"
            << "volume=" << volume << "\n" << "lavamusic=" << (lavaMusic ? 1 : 0) << "\n"
            << "keepplaying=" << (keepPlaying ? 1 : 0) << "\n"
            << "eq=" << eq << "\n" << "leveling=" << (leveling ? 1 : 0) << "\n";
        for (int kind = 0; kind < (int) ListKind::Count; kind++) {
            out << "sort" << kind << "=" << (int) sorts[kind].field * 2 + (sorts[kind].reversed ? 1 : 0) << "\n";
        }
        out.flush();
        if (!out) {
            printf("View: could not save\n");
            return;
        }
    }
    replaceFile(part, path);
}
