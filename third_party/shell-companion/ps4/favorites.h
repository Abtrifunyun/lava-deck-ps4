/**
 * Lava Deck's favorite songs, shared with the quick menu: a path a line, the
 * oldest first, as the app writes it. "Liked" shows them, and "+" (R3) adds
 * the playing song or takes it out. The app reads the file again when it is
 * back in front.
 */
#ifndef SC_FAVORITES_H
#define SC_FAVORITES_H

#include <stddef.h>

#define FAVORITES "/user/data/spin/favorite-songs.txt"

// A song's line in the file, from the shell's path of it: /user/data/... is
// the app's /data/..., and a USB drive's number is left out, as the app does.
static inline const char* favoriteLine(const char* path, char* out, size_t cap) {
    static const char data[] = "/user/data/", usb[] = "/mnt/usb";
    size_t i = 0;
    while (data[i] && path[i] == data[i]) i++;
    if (!data[i]) return path + 5;
    for (i = 0; usb[i] && path[i] == usb[i];) i++;
    if (usb[i] || path[i] < '0' || path[i] > '9' || !cap) return path;
    size_t at = 0;
    for (size_t k = 0; path[k] && at + 1 < cap; k++)
        if (k != i) out[at++] = path[k];
    out[at] = 0;
    return out;
}

// The shell's path of a line, on USB drive `slot` (0 to 7) if it is on one.
// 0 when there is no such path to try.
static inline int favoritePath(const char* line, size_t len, int slot, char* out, size_t cap) {
    static const char data[] = "/data/", usb[] = "/mnt/usb/";
    size_t d = 0, u = 0, at = 0;
    while (d < len && data[d] && line[d] == data[d]) d++;
    while (u < len && usb[u] && line[u] == usb[u]) u++;
    const int onUsb = !usb[u];
    if ((slot && !onUsb) || slot > 7 || len + 6 > cap) return 0;
    if (!data[d])
        for (const char* p = "/user"; *p; p++) out[at++] = *p;
    for (size_t k = 0; k < len; k++) {
        if (onUsb && k == 8) out[at++] = (char)('0' + slot);
        out[at++] = line[k];
    }
    out[at] = 0;
    return (int)at;
}

#endif
