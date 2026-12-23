#ifndef SPIN_SYNC_SETTINGS_H
#define SPIN_SYNC_SETTINGS_H

#include <string>

class SyncSettings {
public:
    static const int LOWEST = -200;
    static const int HIGHEST = 600;
    static const int OUTPUTS = 2;

    explicit SyncSettings(const std::string &file);

    void load();

    bool save() const;

    void nextOutput();

    void change(int milliseconds);

    void reset();

    int delay() const { return delays[output]; }

    const char *outputName() const;

    std::string text() const;

    double heardPosition(double position, double duration, bool looping) const;

private:
    std::string path;
    int output = 0;
    int delays[OUTPUTS];
};

#endif
