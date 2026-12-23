#include "../home_player.h"

extern "C" int32_t lavaSystemStatus(void *status) __asm__("sceSystemServiceGetStatus");

bool isInBackground() {
    alignas(8) uint8_t status[512] = {};
    return lavaSystemStatus(status) == 0 && status[5] != 0;
}

const char *packageId() {
    return LAVA_TITLE_ID;
}
