#include "save_file.h"

#include <cstdio>
#include <fcntl.h>
#include <unistd.h>

static void flushToDisk(const std::string &path) {
#ifndef _WIN32
    const int fd = open(path.c_str(), O_RDWR);
    if (fd >= 0) {
        fsync(fd);
        close(fd);
    }
#else
    (void) path;
#endif
}

bool replaceFile(const std::string &part, const std::string &file) {
    flushToDisk(part);
    if (std::rename(part.c_str(), file.c_str()) == 0) {
        return true;
    }
    std::remove(file.c_str());
    if (std::rename(part.c_str(), file.c_str()) == 0) {
        return true;
    }
    std::remove(part.c_str());
    return false;
}
