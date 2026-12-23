#ifndef SPIN_MILKDROP_H
#define SPIN_MILKDROP_H

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

struct projectm;

class Milkdrop {
public:
    struct Preset {
        std::string file;
        std::string name;
    };

    ~Milkdrop();

    bool start(int width, int height, const std::string &folder, const std::string &saveFolder);

    void addSamples(const int16_t *stereo, size_t frames);

    void render(double now);

    void renderOffscreen(double now);

    void drawSmall(int x, int y, int w, int h);

    void next(bool smooth);

    void previous();

    void toggleHold();

    void steer(float right, float up, float closer, float spin);

    bool toggleFavorite();

    bool setFavoritesOnly(bool only);

    bool isFavorite() const;

    bool isFavoritesOnly() const { return favoritesOnly; }

    int favoriteCount() const { return (int) favorites.size(); }

    void restartSpeedCheck();

    bool isHeld() const { return held; }

    bool isReady() const { return pm != nullptr; }

    std::string presetName() const;

    std::string label() const { return (isFavorite() ? "\u2665 " : "") + presetName(); }

    int presetCount() const { return (int) presets.size(); }

private:
    struct Target {
        unsigned int framebuffer = 0, texture = 0;
        int width = 0, height = 0;

        bool make(int w, int h);

        void drop();

        void drawTo(unsigned int output, int x, int y, int w, int h) const;
    };

    void readIndex(const std::string &folder);

    void readSlowList();

    void readFavorites();

    void saveFavorites() const;

    void reorder();

    void shuffle();

    void load(size_t position, bool smooth);

    void watchSpeed(double now);

    void setResolution(int width, int height);

    void drawFrame(unsigned int output);

    void restoreState() const;

    static void onSwitchRequested(bool hardCut, void *data);

    static void onSwitchFailed(const char *file, const char *message, void *data);

    projectm *pm = nullptr;
    std::vector<Preset> presets;
    std::vector<size_t> order;
    std::set<std::string> slow;
    std::string root;
    std::string slowFile, favoritesFile;
    std::set<std::string> favorites;
    size_t current = 0, playing = 0;
    bool favoritesOnly = false;
    int screenWidth = 0, screenHeight = 0;
    int width = 0, height = 0;
    Target target, window, half;
    float steerRight = 0, steerUp = 0, steerCloser = 0, steerSpin = 0;
    bool held = false;
    bool switchWanted = false;
    bool failed = false;
    int failures = 0;
    int slowInARow = 0;
    double loadedAt = -1;
    double windowStart = -1;
    double lastWatch = -1;
    int windowFrames = 0;
    double cpuTotal = 0;
};

#endif
