#include "song_tags.h"

extern "C" {
#include <libavformat/avformat.h>
}

#include <cstdlib>

static bool isUtf8(const std::string &text) {
    for (size_t i = 0; i < text.size();) {
        const auto c = (unsigned char) text[i++];
        int more = c < 0x80 ? 0 : c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : -1;
        if (more < 0) {
            return false;
        }
        for (; more > 0; more--) {
            if (i >= text.size() || ((unsigned char) text[i++] & 0xC0) != 0x80) {
                return false;
            }
        }
    }
    return true;
}

static std::string clean(const char *value) {
    std::string text = value ? value : "";
    if (!isUtf8(text)) {
        std::string wide;
        for (const char each: text) {
            const auto c = (unsigned char) each;
            if (c < 0x80) {
                wide += (char) c;
            } else {
                wide += (char) (0xC0 | c >> 6);
                wide += (char) (0x80 | (c & 0x3F));
            }
        }
        text = wide;
    }
    for (char &c: text) {
        if (c == '\t' || c == '\n' || c == '\r') {
            c = ' ';
        }
    }
    const auto first = text.find_first_not_of(' ');
    const auto last = text.find_last_not_of(' ');
    return first == std::string::npos ? "" : text.substr(first, last - first + 1);
}

static std::string find(const AVFormatContext *format, const char *key) {
    const AVDictionaryEntry *entry = av_dict_get(format->metadata, key, nullptr, 0);
    for (unsigned i = 0; !entry && i < format->nb_streams; i++) {
        entry = av_dict_get(format->streams[i]->metadata, key, nullptr, 0);
    }
    return clean(entry ? entry->value : nullptr);
}

static int firstNumber(const std::string &text) {
    const auto digit = text.find_first_of("0123456789");
    return digit == std::string::npos ? 0 : atoi(text.c_str() + digit);
}

int interruptedBy(void *flag) {
    return flag && ((const std::atomic<bool> *) flag)->load() ? 1 : 0;
}

bool readSongTags(const std::string &path, SongTags &tags, const std::atomic<bool> *stop) {
    AVFormatContext *format = avformat_alloc_context();
    if (!format) {
        return false;
    }
    format->interrupt_callback.callback = interruptedBy;
    format->interrupt_callback.opaque = (void *) stop;
    if (avformat_open_input(&format, path.c_str(), nullptr, nullptr) < 0) {
        return false;
    }
    tags.title = find(format, "title");
    tags.artist = find(format, "artist");
    tags.albumArtist = find(format, "album_artist");
    tags.album = find(format, "album");
    tags.track = firstNumber(find(format, "track"));
    tags.disc = firstNumber(find(format, "disc"));
    const std::string date = find(format, "date");
    tags.year = date.size() >= 4 ? firstNumber(date.substr(0, 4)) : 0;
    tags.seconds = format->duration > 0 ? (double) format->duration / AV_TIME_BASE : 0;
    for (unsigned i = 0; tags.seconds <= 0 && i < format->nb_streams; i++) {
        const AVStream *stream = format->streams[i];
        if (stream->codecpar->codec_type == AVMEDIA_TYPE_AUDIO && stream->duration > 0) {
            tags.seconds = (double) stream->duration * av_q2d(stream->time_base);
        }
    }
    if (tags.seconds <= 0 && avformat_find_stream_info(format, nullptr) >= 0 && format->duration > 0) {
        tags.seconds = (double) format->duration / AV_TIME_BASE;
    }
    avformat_close_input(&format);
    return true;
}
