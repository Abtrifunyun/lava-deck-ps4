#ifndef SPIN_SORTING_H
#define SPIN_SORTING_H

#include <algorithm>
#include <string>
#include <vector>

enum class SortField {
    Name,
    Year,
    Artist,
    Album,
    Added,
    Track,
    Title,
    Liked
};

enum class ListKind {
    Artists,
    ArtistAlbums,
    AllAlbums,
    Folders,
    AlbumSongs,
    FolderSongs,
    AllSongs,
    FavoriteSongs,
    Count
};

struct SortChoice {
    SortField field = SortField::Name;
    bool reversed = false;
};

struct SortOption {
    SortField field;
    const char *label;
};

const std::vector<SortOption> &sortOptions(ListKind kind);

std::string directionText(SortField field, bool reversed);

std::string sortText(ListKind kind, const SortChoice &choice);

template<typename Less>
void sortItems(std::vector<int> &items, const SortChoice &choice, Less less) {
    if (choice.field == SortField::Track) {
        if (choice.reversed) {
            std::reverse(items.begin(), items.end());
        }
        return;
    }
    if (choice.reversed) {
        std::stable_sort(items.begin(), items.end(), [&](int a, int b) { return less(b, a); });
    } else {
        std::stable_sort(items.begin(), items.end(), less);
    }
}

class ViewSettings {
public:
    explicit ViewSettings(const std::string &file);

    void load();

    void save() const;

    int view = 0;
    bool favoritesOnly = false;
    bool shuffled = false;
    bool lavaMusic = true;
    bool keepPlaying = true;
    int eq = 0;
    bool leveling = false;
    std::string theme;
    int volume = 100;

    SortChoice &sort(ListKind kind) { return sorts[(int) kind]; }

private:
    std::string path;
    SortChoice sorts[(int) ListKind::Count];
};

#endif
