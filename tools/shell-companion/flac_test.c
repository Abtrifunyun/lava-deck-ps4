#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../third_party/shell-companion/ps4/bgm/flac.h"

static int readFile(void* user, void* to, size_t bytes) {
    return (int)fread(to, 1, bytes, (FILE*)user);
}

static int seekFile(void* user, uint64_t offset) {
    return fseek((FILE*)user, (long)offset, SEEK_SET);
}

int main(int argc, char** argv) {
    static Flac flac;
    static FlacTags tags;
    static int32_t work[FLAC_WORK];
    if (argc < 3) return 2;
    FILE* in = fopen(argv[1], "rb");
    if (!in) return 2;
    fseek(in, 0, SEEK_END);
    const long size = ftell(in);
    fseek(in, 0, SEEK_SET);
    if (!flacOpen(&flac, readFile, seekFile, in, (uint64_t)size, work, &tags)) {
        printf("not opened\n");
        return 1;
    }
    printf("%d Hz, %d channel(s), %d bits, %llu frames, title \"%s\", artist \"%s\", album \"%s\", art %llu at %llu\n",
           flac.hz, flac.channels, flac.depth, (unsigned long long)flac.total, tags.title, tags.artist, tags.album,
           (unsigned long long)tags.artLength, (unsigned long long)tags.artOffset);
    if (argc > 3 && !flacGo(&flac, strtoull(argv[3], NULL, 10))) {
        printf("no such place\n");
        return 1;
    }
    FILE* out = fopen(argv[2], "wb");
    int16_t frame[2];
    unsigned long long count = 0;
    while (flacNext(&flac, frame)) {
        fwrite(frame, 2, 2, out);
        count++;
    }
    fclose(out);
    printf("%llu frames written\n", count);
    return 0;
}
