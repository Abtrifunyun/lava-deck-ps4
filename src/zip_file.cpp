#include "zip_file.h"

#include <fstream>
#include <iterator>
#include <zlib.h>

static const size_t MAX_ZIP = 64 * 1024 * 1024;
static const uint32_t MAX_ENTRY = 16 * 1024 * 1024;
static const size_t END_SIZE = 22, CENTRAL_SIZE = 46, LOCAL_SIZE = 30;

uint32_t ZipFile::number(size_t at, int bytes) const {
    uint32_t value = 0;
    for (int i = 0; i < bytes; i++) {
        value |= (uint32_t) (uint8_t) data[at + (size_t) i] << (8 * i);
    }
    return value;
}

bool ZipFile::open(const std::string &path) {
    entries.clear();
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in || (size_t) in.tellg() > MAX_ZIP || (size_t) in.tellg() < END_SIZE) {
        return false;
    }
    data.resize((size_t) in.tellg());
    in.seekg(0);
    if (!in.read(&data[0], (std::streamsize) data.size())) {
        return false;
    }
    const size_t end = data.rfind(std::string("PK\5\6", 4));
    if (end == std::string::npos || end + END_SIZE > data.size()) {
        return false;
    }
    const uint32_t count = number(end + 10, 2);
    size_t at = number(end + 16, 4);
    for (uint32_t i = 0; i < count; i++) {
        if (at + CENTRAL_SIZE > data.size() || number(at, 4) != 0x02014b50) {
            return false;
        }
        const size_t length = number(at + 28, 2);
        if (at + CENTRAL_SIZE + length > data.size()) {
            return false;
        }
        entries.push_back({data.substr(at + CENTRAL_SIZE, length), number(at + 10, 2), number(at + 16, 4), number(at + 20, 4),
                           number(at + 24, 4), number(at + 42, 4)});
        at += CENTRAL_SIZE + length + number(at + 30, 2) + number(at + 32, 2);
    }
    return !entries.empty();
}

bool ZipFile::read(const Entry &entry, std::string &out) const {
    const size_t head = entry.offset;
    if (entry.size > MAX_ENTRY || head + LOCAL_SIZE > data.size() || number(head, 4) != 0x04034b50) {
        return false;
    }
    const size_t start = head + LOCAL_SIZE + number(head + 26, 2) + number(head + 28, 2);
    if (start > data.size() || entry.packed > data.size() - start) {
        return false;
    }
    if (entry.method == 0) {
        out = data.substr(start, entry.packed);
    } else if (entry.method == 8) {
        out.assign(entry.size, '\0');
        z_stream stream{};
        if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) {
            return false;
        }
        stream.next_in = (Bytef *) data.data() + start;
        stream.avail_in = entry.packed;
        stream.next_out = (Bytef *) &out[0];
        stream.avail_out = entry.size;
        const int result = inflate(&stream, Z_FINISH);
        inflateEnd(&stream);
        if (result != Z_STREAM_END) {
            return false;
        }
    } else {
        return false;
    }
    return out.size() == entry.size && crc32(0, (const Bytef *) out.data(), (uInt) out.size()) == entry.crc;
}
