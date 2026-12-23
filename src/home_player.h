#ifndef SPIN_HOME_PLAYER_H
#define SPIN_HOME_PLAYER_H

#include "player.h"

bool isInBackground();

const char *packageId();

void showNotice(const char *text);

class HomePlayer {
public:
    explicit HomePlayer(const std::string &folder) : folder(folder) {}

    void writeAudio(int eq, bool leveling) const;

    Player::Place start(bool wanted);

    void update(Player &player, bool wanted);

    void updateCovers(const Player &player, Covers &covers);

    void stop();

    bool isReady() const { return ready; }

private:
    bool open();

    bool handOver(Player &player);

    void takeBack(Player &player);

    Player::Place readQueue() const;

    void takeGain() const;

    std::string tileFile(const std::string &album) const;

    std::string folder;
    bool ready = false, tried = false, handed = false, away = false;
    int frames = 0, offset = 0;
    size_t tiledSongs = 0;
    unsigned int tiledEpoch = 0;
};

#endif
