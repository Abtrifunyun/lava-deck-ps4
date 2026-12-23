#include "../home_player.h"

#include <cstdio>
#include <orbis/libkernel.h>

extern "C" int32_t lavaSystemStatus(void *status) __asm__("sceSystemServiceGetStatus");

bool isInBackground() {
    alignas(8) uint8_t status[512] = {};
    return lavaSystemStatus(status) == 0 && status[5] != 0;
}

const char *packageId() {
    return LAVA_TITLE_ID;
}

void showNotice(const char *text) {
    OrbisNotificationRequest notice{};
    notice.targetId = -1;
    snprintf(notice.message, sizeof(notice.message), "%s", text);
    sceKernelSendNotificationRequest(0, &notice, sizeof(notice), 0);
}
