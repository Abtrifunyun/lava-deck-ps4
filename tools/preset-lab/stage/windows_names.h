#pragma once
#ifdef __cplusplus
#include <direct.h>
#include <io.h>
#include <sys/stat.h>
inline int mkdir(const char *path, int) { return _mkdir(path); }
#endif
