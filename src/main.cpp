#include "spin_app.h"
#include "network.h"
#include "ps4_kit.h"

#include <cstdio>
#include <ctime>
#include <fcntl.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

#define SPIN_DATA_DIR "/data/spin"

extern "C" size_t lavaDirectMemory(void) __asm__("sceKernelGetDirectMemorySize");
extern "C" int32_t lavaFlexibleFree(size_t *size) __asm__("sceKernelAvailableFlexibleMemorySize");

static void openLog() {
    mkdir(SPIN_DATA_DIR, 0777);
    rename(SPIN_DATA_DIR "/spin.log", SPIN_DATA_DIR "/spin-previous.log");
    int fd = open(SPIN_DATA_DIR "/spin.log", O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0) {
        return;
    }
    dup2(fd, STDOUT_FILENO);
    dup2(fd, STDERR_FILENO);
    if (fd > STDERR_FILENO) {
        close(fd);
    }
    setvbuf(stdout, nullptr, _IOLBF, 1024);
    char date[32] = "unknown";
    time_t now = time(nullptr);
    if (struct tm *utc = gmtime(&now)) {
        strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", utc);
    }
    printf("Lava Deck %i.%i (built %s %s) log started %s UTC, PS4 Pro mode %s\n", __VERSION_MAJOR__, __VERSION_MINOR__,
           __DATE__, __TIME__, date, isProMode() ? "on" : "off");
    size_t flexible = 0;
    lavaFlexibleFree(&flexible);
    printf("Memory: %zu MiB direct, %zu MiB flexible free\n", lavaDirectMemory() >> 20, flexible >> 20);
}

int main() {
    openLog();
    PictureSize picture(SPIN_DATA_DIR "/picture.txt");
    picture.start();
    auto *app = new SpinApp(picture, SPIN_DATA_DIR);
    for (int i = 0; i < 4 && app->isRunning(); i++) {
        app->flip();
    }
    app->startVisuals();
    while (app->isRunning()) {
        app->flip();
    }
    printf("Spin: closing\n");
    app->stopAudio();
    ps4_kit_exit(0);
}
