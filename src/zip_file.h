#ifndef SPIN_ZIP_FILE_H
#define SPIN_ZIP_FILE_H

#include <cstdint>
#include <string>
#include <vector>

class ZipFile {
public:
    struct Entry {
        std::string name;
        uint32_t method, crc, packed, size, offset;
    };

    bool open(const std::string &path);

    const std::vector<Entry> &getEntries() const { return entries; }

    bool read(const Entry &entry, std::string &out) const;

private:
    uint32_t number(size_t at, int bytes) const;

    std::string data;
    std::vector<Entry> entries;
};

#endif
