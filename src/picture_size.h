#ifndef SPIN_PICTURE_SIZE_H
#define SPIN_PICTURE_SIZE_H

#include <string>

class PictureSize {
public:
    explicit PictureSize(const std::string &file) : file(file) {}

    void start();

    int width() const { return active ? 3840 : 1920; }

    int height() const { return active ? 2160 : 1080; }

    bool is4k() const { return active; }

    bool isOffered() const { return offered; }

    bool needsConfirm() const { return active && state == State::Trying; }

    bool failedLastTime() const { return failed; }

    void confirm();

    void started();

    void giveUp();

    void toggle();

    std::string text() const;

private:
    enum class State {
        New,
        Trying,
        Kept
    };

    void save() const;

    std::string file;
    State state = State::New;
    bool wanted = false, active = false, offered = false, failed = false, checking = false, booting = false;
};

#endif
