#ifndef SPIN_SONG_TAGS_H
#define SPIN_SONG_TAGS_H

#include <atomic>
#include <string>

struct SongTags {
    std::string title;
    std::string artist;
    std::string albumArtist;
    std::string album;
    int track = 0;
    int disc = 0;
    int year = 0;
    double seconds = 0;
    long long added = 0;
};

bool readSongTags(const std::string &path, SongTags &tags, const std::atomic<bool> *stop = nullptr);

int interruptedBy(void *flag);

#endif
