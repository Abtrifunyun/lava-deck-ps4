#include "json.h"

#include <cstdlib>
#include <cstring>

static void skipSpace(const std::string &text, size_t &at) {
    while (at < text.size() && strchr(" \t\r\n", text[at])) {
        at++;
    }
}

static void addCharacter(std::string &out, unsigned int code) {
    if (code < 0x80) {
        out += (char) code;
    } else if (code < 0x800) {
        out += (char) (0xC0 | code >> 6);
        out += (char) (0x80 | (code & 0x3F));
    } else if (code < 0x10000) {
        out += (char) (0xE0 | code >> 12);
        out += (char) (0x80 | (code >> 6 & 0x3F));
        out += (char) (0x80 | (code & 0x3F));
    } else {
        out += (char) (0xF0 | code >> 18);
        out += (char) (0x80 | (code >> 12 & 0x3F));
        out += (char) (0x80 | (code >> 6 & 0x3F));
        out += (char) (0x80 | (code & 0x3F));
    }
}

bool Json::readString(const std::string &text, size_t &at, std::string &out) {
    if (at >= text.size() || text[at] != '"') {
        return false;
    }
    unsigned int high = 0;
    for (at++; at < text.size(); at++) {
        if (text[at] == '"') {
            at++;
            return true;
        }
        if (text[at] != '\\') {
            out += text[at];
            continue;
        }
        if (++at >= text.size()) {
            return false;
        }
        switch (text[at]) {
            case 'n':
                out += '\n';
                break;
            case 't':
                out += '\t';
                break;
            case 'r':
            case 'b':
            case 'f':
                break;
            case 'u': {
                if (at + 4 >= text.size()) {
                    return false;
                }
                const auto code = (unsigned int) strtoul(text.substr(at + 1, 4).c_str(), nullptr, 16);
                at += 4;
                if (code >= 0xD800 && code < 0xDC00) {
                    high = code;
                } else if (code >= 0xDC00 && code < 0xE000) {
                    addCharacter(out, 0x10000 + ((high & 0x3FF) << 10) + (code & 0x3FF));
                } else {
                    addCharacter(out, code);
                }
                break;
            }
            default:
                out += text[at];
        }
    }
    return false;
}

bool Json::read(const std::string &text, size_t &at, Json &out, int depth) {
    skipSpace(text, at);
    if (at >= text.size() || depth > 32) {
        return false;
    }
    if (text[at] == '"') {
        return readString(text, at, out.value);
    }
    const bool object = text[at] == '{';
    if (object || text[at] == '[') {
        const char end = object ? '}' : ']';
        at++;
        skipSpace(text, at);
        if (at < text.size() && text[at] == end) {
            at++;
            return true;
        }
        while (at < text.size()) {
            std::string name;
            if (object) {
                skipSpace(text, at);
                if (!readString(text, at, name)) {
                    return false;
                }
                skipSpace(text, at);
                if (at >= text.size() || text[at++] != ':') {
                    return false;
                }
            }
            Json child;
            if (!read(text, at, child, depth + 1)) {
                return false;
            }
            if (object) {
                out.fields.emplace_back(name, std::move(child));
            } else {
                out.list.push_back(std::move(child));
            }
            skipSpace(text, at);
            if (at >= text.size()) {
                return false;
            }
            if (text[at] == end) {
                at++;
                return true;
            }
            if (text[at++] != ',') {
                return false;
            }
        }
        return false;
    }
    const size_t start = at;
    while (at < text.size() && !strchr(",]} \t\r\n", text[at])) {
        at++;
    }
    out.value = text.substr(start, at - start);
    return at > start;
}

Json Json::parse(const std::string &text) {
    Json out;
    size_t at = 0;
    return read(text, at, out, 0) ? out : Json();
}

const Json &Json::operator[](const char *name) const {
    static const Json none;
    for (const auto &field: fields) {
        if (field.first == name) {
            return field.second;
        }
    }
    return none;
}

int Json::number() const {
    return atoi(value.c_str());
}
