#ifndef SPIN_JSON_H
#define SPIN_JSON_H

#include <string>
#include <utility>
#include <vector>

class Json {
public:
    static Json parse(const std::string &text);

    const Json &operator[](const char *name) const;

    const std::vector<Json> &items() const { return list; }

    const std::string &text() const { return value; }

    int number() const;

private:
    static bool read(const std::string &text, size_t &at, Json &out, int depth);

    static bool readString(const std::string &text, size_t &at, std::string &out);

    std::string value;
    std::vector<Json> list;
    std::vector<std::pair<std::string, Json>> fields;
};

#endif
