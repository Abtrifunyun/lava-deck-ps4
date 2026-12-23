#include "covers.h"
#include "cross2d/skeleton/stb_image.h"
#include "cross2d/skeleton/stb_image_write.h"

extern "C" {
#include <libavformat/avformat.h>
}

#include <dirent.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>

static const size_t MAX_KNOWN = 400;
static const size_t MIN_KNOWN = 40;
static const double KNOWN_BYTES = 40e6;
static const size_t MAX_WANTED = 48;
static const int MAX_SIDE = 4096;
static const int TILE_SIZE = 192;
static const int TILE_QUALITY = 90;

static bool readFile(const std::string &path, std::vector<uint8_t> &data) {
    std::ifstream in(path, std::ios::binary);
    data.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return !data.empty();
}

static bool readEmbedded(const std::string &path, std::vector<uint8_t> &data) {
    AVFormatContext *format = nullptr;
    if (path.empty() || avformat_open_input(&format, path.c_str(), nullptr, nullptr) < 0) {
        return false;
    }
    const AVPacket *best = nullptr;
    for (unsigned i = 0; i < format->nb_streams; i++) {
        const AVStream *stream = format->streams[i];
        if (!(stream->disposition & AV_DISPOSITION_ATTACHED_PIC) || stream->attached_pic.size <= 0) {
            continue;
        }
        const AVDictionaryEntry *kind = av_dict_get(stream->metadata, "comment", nullptr, 0);
        const bool front = kind && strstr(kind->value, "front");
        if (!best || front) {
            best = &stream->attached_pic;
        }
        if (front) {
            break;
        }
    }
    if (best) {
        data.assign(best->data, best->data + best->size);
    }
    avformat_close_input(&format);
    return best != nullptr;
}

static std::vector<uint8_t> shrink(const uint8_t *pixels, int width, int height, int size) {
    const int side = std::min(width, height);
    const int left = (width - side) / 2, top = (height - side) / 2;
    std::vector<uint8_t> out((size_t) size * (size_t) size * 4);
    for (int y = 0; y < size; y++) {
        const int y0 = top + (int) ((long long) y * side / size);
        const int y1 = std::max(y0 + 1, top + (int) ((long long) (y + 1) * side / size));
        for (int x = 0; x < size; x++) {
            const int x0 = left + (int) ((long long) x * side / size);
            const int x1 = std::max(x0 + 1, left + (int) ((long long) (x + 1) * side / size));
            unsigned long long sum[3] = {0, 0, 0};
            for (int sy = y0; sy < y1; sy++) {
                const uint8_t *from = pixels + ((size_t) sy * (size_t) width + (size_t) x0) * 4;
                for (int sx = x0; sx < x1; sx++, from += 4) {
                    sum[0] += from[0];
                    sum[1] += from[1];
                    sum[2] += from[2];
                }
            }
            const auto count = (unsigned long long) (y1 - y0) * (unsigned long long) (x1 - x0);
            uint8_t *to = &out[((size_t) y * (size_t) size + (size_t) x) * 4];
            for (int c = 0; c < 3; c++) {
                to[c] = (uint8_t) ((sum[c] + count / 2) / count);
            }
            to[3] = 255;
        }
    }
    return out;
}

Covers::Covers(int small, int large)
        : smallSize(small), largeSize(large),
          maxKnown(std::max(MIN_KNOWN, std::min(MAX_KNOWN, (size_t) (KNOWN_BYTES / (4.0 * large * large))))) {
    worker = std::thread(&Covers::run, this);
}

Covers::~Covers() {
    stop();
}

void Covers::stop() {
    {
        std::lock_guard<std::mutex> lock(mutex);
        stopping = true;
    }
    wake.notify_all();
    if (worker.joinable()) {
        worker.join();
    }
}

bool Covers::find(const CoverRequest &request, std::shared_ptr<const Cover> &cover) {
    std::lock_guard<std::mutex> lock(mutex);
    const auto found = known.find(request.key);
    if (found != known.end()) {
        found->second.used = ++clock;
        cover = found->second.cover;
        return true;
    }
    const auto same = [&](const CoverRequest &other) { return other.key == request.key; };
    if (wanted.empty() || !same(wanted.back())) {
        const auto queued = std::find_if(wanted.begin(), wanted.end(), same);
        if (queued == wanted.end()) {
            wanted.push_back(request);
            if (wanted.size() > MAX_WANTED) {
                wanted.erase(wanted.begin());
            }
            wake.notify_one();
        }
    }
    return false;
}

void Covers::retryMissing() {
    {
        std::lock_guard<std::mutex> lock(folderMutex);
        folderPictures.clear();
    }
    std::lock_guard<std::mutex> lock(mutex);
    for (auto it = known.begin(); it != known.end();) {
        it = it->second.cover ? std::next(it) : known.erase(it);
    }
    epoch++;
}

void Covers::forget(const std::string &prefix) {
    std::lock_guard<std::mutex> lock(mutex);
    for (auto it = known.begin(); it != known.end();) {
        it = it->first.rfind(prefix, 0) == 0 ? known.erase(it) : std::next(it);
    }
    epoch++;
}

std::string Covers::folderPicture(const std::string &song) {
    std::string folder = song.substr(0, song.rfind('/'));
    for (int level = 0; level < 3; level++) {
        if (std::count(folder.begin(), folder.end(), '/') < 3) {
            break;
        }
        std::string picture;
        bool checked;
        {
            std::lock_guard<std::mutex> lock(folderMutex);
            const auto found = folderPictures.find(folder);
            checked = found != folderPictures.end();
            if (checked) {
                picture = found->second;
            }
        }
        if (!checked) {
            static const char *names[] = {"cover", "folder", "front", "album"};
            int best = 99;
            if (DIR *dir = opendir(folder.c_str())) {
                while (struct dirent *entry = readdir(dir)) {
                    std::string name = entry->d_name;
                    std::string plain = name;
                    std::transform(plain.begin(), plain.end(), plain.begin(), [](unsigned char c) { return std::tolower(c); });
                    const auto dot = plain.rfind('.');
                    if (plain[0] == '.' || dot == std::string::npos) {
                        continue;
                    }
                    const std::string kind = plain.substr(dot);
                    if (kind != ".jpg" && kind != ".jpeg" && kind != ".png") {
                        continue;
                    }
                    if (plain.find("back") != std::string::npos || plain.find("inlay") != std::string::npos ||
                        plain.find("booklet") != std::string::npos) {
                        continue;
                    }
                    for (int i = 0; i < 4; i++) {
                        const bool exact = plain.substr(0, dot) == names[i];
                        const int rank = exact ? i : plain.find(names[i]) == std::string::npos ? 99 : 10 + i;
                        if (rank < best) {
                            best = rank;
                            picture = folder + "/" + name;
                        }
                    }
                }
                closedir(dir);
            }
            std::lock_guard<std::mutex> lock(folderMutex);
            folderPictures[folder] = picture;
        }
        if (!picture.empty()) {
            return picture;
        }
        folder = folder.substr(0, folder.rfind('/'));
    }
    return "";
}

bool Covers::readPicture(const CoverRequest &request, std::vector<uint8_t> &data) {
    if (!request.folderFirst && readEmbedded(request.song, data)) {
        return true;
    }
    if (!request.song.empty()) {
        const std::string picture = folderPicture(request.song);
        if (!picture.empty() && readFile(picture, data)) {
            return true;
        }
    }
    if (!request.saved.empty() && readFile(request.saved, data)) {
        return true;
    }
    return request.folderFirst && readEmbedded(request.song, data);
}

bool Covers::hasLocal(const CoverRequest &request) {
    std::vector<uint8_t> data;
    return readPicture(request, data);
}

static uint8_t *decode(const std::vector<uint8_t> &data, int &width, int &height) {
    int parts = 0;
    if (!stbi_info_from_memory(data.data(), (int) data.size(), &width, &height, &parts) || width > MAX_SIDE ||
        height > MAX_SIDE) {
        return nullptr;
    }
    return stbi_load_from_memory(data.data(), (int) data.size(), &width, &height, &parts, 4);
}

static void append(void *to, void *data, int size) {
    const auto *from = (const uint8_t *) data;
    auto *out = (std::vector<uint8_t> *) to;
    out->insert(out->end(), from, from + size);
}

bool Covers::makeTile(const CoverTile &tile) {
    if (access(tile.file.c_str(), F_OK) == 0) {
        return false;
    }
    for (const CoverRequest &request: tile.from) {
        std::vector<uint8_t> data, jpeg;
        if (stopping || !readPicture(request, data)) {
            continue;
        }
        int width = 0, height = 0;
        uint8_t *pixels = decode(data, width, height);
        if (!pixels) {
            continue;
        }
        const std::vector<uint8_t> small = shrink(pixels, width, height, TILE_SIZE);
        stbi_image_free(pixels);
        if (!stbi_write_jpg_to_func(append, &jpeg, TILE_SIZE, TILE_SIZE, 4, small.data(), TILE_QUALITY)) {
            return false;
        }
        const std::string part = tile.file + ".part";
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        out.write((const char *) jpeg.data(), (std::streamsize) jpeg.size());
        out.close();
        if (out && std::rename(part.c_str(), tile.file.c_str()) == 0) {
            return true;
        }
        std::remove(part.c_str());
        return false;
    }
    return false;
}

void Covers::makeTiles(std::vector<CoverTile> next) {
    std::lock_guard<std::mutex> lock(mutex);
    tiles = std::move(next);
    std::reverse(tiles.begin(), tiles.end());
    tilesMade = 0;
    wake.notify_one();
}

std::shared_ptr<const Cover> Covers::make(const std::vector<uint8_t> &data) const {
    int width = 0, height = 0;
    uint8_t *pixels = decode(data, width, height);
    if (!pixels) {
        return nullptr;
    }
    auto cover = std::make_shared<Cover>();
    cover->small = shrink(pixels, width, height, smallSize);
    cover->large = shrink(pixels, width, height, largeSize);
    stbi_image_free(pixels);
    return cover;
}

void Covers::run() {
    while (!stopping) {
        CoverRequest request;
        {
            std::unique_lock<std::mutex> lock(mutex);
            wake.wait(lock, [&] { return stopping || !wanted.empty() || !tiles.empty(); });
            if (stopping) {
                return;
            }
            if (wanted.empty()) {
                const CoverTile tile = std::move(tiles.back());
                tiles.pop_back();
                const bool last = tiles.empty();
                lock.unlock();
                const bool made = makeTile(tile);
                lock.lock();
                tilesMade += made;
                if (last && tiles.empty() && tilesMade > 0) {
                    printf("Covers: %d small covers made for the home screen\n", tilesMade);
                }
                continue;
            }
            request = wanted.back();
        }
        std::vector<uint8_t> data;
        std::shared_ptr<const Cover> cover;
        if (readPicture(request, data)) {
            cover = make(data);
            if (!cover) {
                printf("Covers: cannot read the picture for %s\n", request.song.c_str());
            }
        }
        std::lock_guard<std::mutex> lock(mutex);
        wanted.erase(std::remove_if(wanted.begin(), wanted.end(),
                                    [&](const CoverRequest &other) { return other.key == request.key; }), wanted.end());
        known[request.key] = {cover, ++clock};
        if (known.size() > maxKnown) {
            auto oldest = known.begin();
            for (auto it = known.begin(); it != known.end(); ++it) {
                if (it->second.used < oldest->second.used) {
                    oldest = it;
                }
            }
            known.erase(oldest);
        }
    }
}
