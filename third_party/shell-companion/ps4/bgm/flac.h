// SPDX-License-Identifier: GPL-3.0-only

#ifndef SC_PS4_FLAC_H
#define SC_PS4_FLAC_H

#include <stddef.h>
#include <stdint.h>

#define FLAC_BUFFER 65536
#define FLAC_BLOCK 65536
#define FLAC_WORK (FLAC_BLOCK * 3)
#define FLAC_TEXT 300

typedef int (*FlacRead)(void* user, void* to, size_t bytes);
typedef int (*FlacSeek)(void* user, uint64_t offset);

typedef struct {
    char title[FLAC_TEXT], artist[FLAC_TEXT], album[FLAC_TEXT];
    uint64_t artOffset, artLength;
} FlacTags;

typedef struct {
    FlacRead read;
    FlacSeek seek;
    void* user;
    int32_t* work;
    uint64_t size, audioAt, total;
    uint64_t base;
    size_t at, have, crcAt;
    uint64_t cache;
    int bits, failed;
    uint16_t crc;
    int hz, channels, depth, maxBlock;
    int frames, next;
    uint64_t first;
    uint8_t buffer[FLAC_BUFFER];
} Flac;

int flacOpen(Flac* f, FlacRead read, FlacSeek seek, void* user, uint64_t size, int32_t* work, FlacTags* tags);

int flacNext(Flac* f, int16_t out[2]);

int flacGo(Flac* f, uint64_t frame);

#endif
