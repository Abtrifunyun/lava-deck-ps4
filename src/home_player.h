#ifndef SPIN_HOME_PLAYER_H
#define SPIN_HOME_PLAYER_H

#include "player.h"

bool isInBackground();

const char *packageId();

class HomePlayer {
public:
    enum Menu { Off, Observe, On };

    explicit HomePlayer(const std::string &folder) : folder(folder) {}

    void setMenu(Menu m) { menu = m; }

    void writeAudio(int eq, bool leveling) const;

    bool isStale() const { return staleModule; }

    Player::Place start(bool wanted);

    void update(Player &player, bool wanted);

    // Dev: if a trigger file appears (dropped over FTP), reload the plugin live
    // so a new build takes effect with no app relaunch or reboot (test builds).
    void checkReload();

    void stop();

    bool isReady() const { return ready; }

private:
    bool open();

    bool handOver(Player &player);

    void takeBack(Player &player);

    Player::Place readQueue() const;

    std::string folder;
    Menu menu = Off;
    bool ready = false, tried = false, handed = false, away = false, staleModule = false;
    int frames = 0, offset = 0;
};

#endif
