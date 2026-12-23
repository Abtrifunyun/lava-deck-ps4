// SPDX-License-Identifier: GPL-3.0-only

#include "flac.h"

void* memset(void* d, int c, size_t n);
void* memmove(void* d, const void* s, size_t n);

typedef struct {
    uint64_t at, first;
    int block, mode;
} Header;

static uint16_t crc16(uint16_t crc, const uint8_t* data, size_t bytes) {
    static uint16_t table[256];
    if (!table[1]) {
        for (int i = 0; i < 256; i++) {
            uint16_t v = (uint16_t)(i << 8);
            for (int k = 0; k < 8; k++) v = (uint16_t)(v & 0x8000 ? (v << 1) ^ 0x8005 : v << 1);
            table[i] = v;
        }
    }
    for (size_t i = 0; i < bytes; i++) crc = (uint16_t)((crc << 8) ^ table[(crc >> 8) ^ data[i]]);
    return crc;
}

static int more(Flac* f) {
    const size_t keep = f->have < 8 ? f->have : 8, drop = f->have - keep;
    if (f->crcAt < drop) {
        f->crc = crc16(f->crc, f->buffer + f->crcAt, drop - f->crcAt);
        f->crcAt = drop;
    }
    f->crcAt -= drop;
    memmove(f->buffer, f->buffer + drop, keep);
    f->base += drop;
    f->at = f->have = keep;
    const int got = f->read(f->user, f->buffer + keep, FLAC_BUFFER - keep);
    if (got <= 0) return 0;
    f->have += (size_t)got;
    return 1;
}

static void refill(Flac* f) {
    while (f->bits <= 56) {
        if (f->at == f->have && !more(f)) return;
        f->cache |= (uint64_t)f->buffer[f->at++] << (56 - f->bits);
        f->bits += 8;
    }
}

static uint32_t take(Flac* f, int count) {
    if (count == 0) return 0;
    if (f->bits < count) {
        refill(f);
        if (f->bits < count) {
            f->failed = 1;
            f->cache = 0;
            f->bits = 0;
            return 0;
        }
    }
    const uint32_t value = (uint32_t)(f->cache >> (64 - count));
    f->cache <<= count;
    f->bits -= count;
    return value;
}

static int32_t takeSigned(Flac* f, int count) {
    return (int32_t)(take(f, count) << (32 - count)) >> (32 - count);
}

static uint32_t unary(Flac* f) {
    uint32_t zeros = 0;
    for (;;) {
        if (f->bits == 0) {
            refill(f);
            if (f->bits == 0) {
                f->failed = 1;
                return 0;
            }
        }
        if (f->cache == 0) {
            zeros += (uint32_t)f->bits;
            f->bits = 0;
            continue;
        }
        const int lead = __builtin_clzll(f->cache);
        f->cache <<= lead;
        f->cache <<= 1;
        f->bits -= lead + 1;
        return zeros + (uint32_t)lead;
    }
}

static uint64_t place(const Flac* f) {
    return f->base + f->at - (size_t)(f->bits / 8);
}

static void go(Flac* f, uint64_t offset) {
    f->cache = 0;
    f->bits = 0;
    f->failed = 0;
    if (offset >= f->base && offset <= f->base + f->have) {
        f->at = (size_t)(offset - f->base);
    } else {
        f->seek(f->user, offset);
        f->base = offset;
        f->at = f->have = 0;
    }
    f->crcAt = f->at;
}

static uint32_t headerByte(Flac* f, uint8_t* crc) {
    const uint32_t value = take(f, 8);
    uint8_t c = (uint8_t)(*crc ^ value);
    for (int k = 0; k < 8; k++) c = (uint8_t)(c & 0x80 ? (c << 1) ^ 0x07 : c << 1);
    *crc = c;
    return value;
}

static int header(Flac* f, Header* h) {
    static const int rates[12] = {0, 88200, 176400, 192000, 8000, 16000, 22050, 24000, 32000, 44100, 48000, 96000};
    static const int depths[8] = {0, 8, 12, -1, 16, 20, 24, 32};
    uint8_t crc = 0;
    f->failed = 0;
    f->crc = 0;
    f->crcAt = f->at - (size_t)(f->bits / 8);
    h->at = place(f);
    if (headerByte(f, &crc) != 0xFF) return 0;
    const uint32_t strategy = headerByte(f, &crc);
    if ((strategy & 0xFE) != 0xF8) return 0;
    const uint32_t shape = headerByte(f, &crc), kind = headerByte(f, &crc);
    const int blockCode = (int)(shape >> 4), rateCode = (int)(shape & 15), depth = depths[(kind >> 1) & 7];
    h->mode = (int)(kind >> 4);
    if (!blockCode || rateCode == 15 || h->mode > 10 || depth < 0 || (kind & 1)) return 0;
    const uint32_t lead = headerByte(f, &crc);
    int extra = 0;
    uint64_t number = lead;
    if (lead >= 0x80) {
        if (lead < 0xC0 || lead == 0xFF) return 0;
        while (extra < 6 && (lead & (0x40u >> extra))) extra++;
        number = extra >= 6 ? 0 : lead & (0x3Fu >> extra);
    }
    for (int i = 0; i < extra; i++) {
        const uint32_t next = headerByte(f, &crc);
        if ((next & 0xC0) != 0x80) return 0;
        number = number << 6 | (next & 0x3F);
    }
    if (blockCode == 1) h->block = 192;
    else if (blockCode <= 5) h->block = 576 << (blockCode - 2);
    else if (blockCode == 6) h->block = (int)headerByte(f, &crc) + 1;
    else if (blockCode == 7) {
        const uint32_t high = headerByte(f, &crc);
        h->block = (int)(high << 8 | headerByte(f, &crc)) + 1;
    } else h->block = 256 << (blockCode - 8);
    int hz = f->hz;
    if (rateCode == 12) hz = (int)headerByte(f, &crc) * 1000;
    else if (rateCode > 12) {
        const uint32_t high = headerByte(f, &crc);
        hz = (int)(high << 8 | headerByte(f, &crc)) * (rateCode == 14 ? 10 : 1);
    } else if (rateCode) hz = rates[rateCode];
    const uint8_t wanted = crc;
    if (take(f, 8) != wanted || f->failed) return 0;
    if (hz != f->hz || (depth && depth != f->depth) || h->block > f->maxBlock) return 0;
    if ((h->mode < 8 ? h->mode + 1 : 2) != f->channels) return 0;
    h->first = strategy & 1 ? number : number * (uint64_t)f->maxBlock;
    return !f->total || h->first < f->total;
}

static int find(Flac* f, Header* h, uint64_t from, uint64_t limit) {
    go(f, from);
    uint32_t before = 0;
    while (place(f) <= limit) {
        const uint32_t value = take(f, 8);
        if (f->failed) return 0;
        if (before == 0xFF && (value & 0xFE) == 0xF8) {
            const uint64_t at = place(f) - 2;
            if (at >= limit) return 0;
            go(f, at);
            if (header(f, h)) return 1;
            go(f, at + 1);
            before = 0;
            continue;
        }
        before = value;
    }
    return 0;
}

static int residual(Flac* f, int32_t* out, int block, int order) {
    const uint32_t method = take(f, 2);
    if (method > 1) return 0;
    const int width = method ? 5 : 4, parts = (int)take(f, 4), each = block >> parts;
    const uint32_t escape = method ? 31 : 15;
    if (each << parts != block || each < order) return 0;
    int at = order;
    for (int p = 0; p < 1 << parts; p++) {
        const uint32_t low = take(f, width);
        const int end = each * (p + 1);
        if (low == escape) {
            const int raw = (int)take(f, 5);
            for (; at < end; at++) out[at] = raw ? takeSigned(f, raw) : 0;
        } else {
            for (; at < end && !f->failed; at++) {
                const uint32_t high = unary(f);
                const uint32_t value = high << low | take(f, (int)low);
                out[at] = (int32_t)(value >> 1) ^ -(int32_t)(value & 1);
            }
        }
        if (f->failed) return 0;
    }
    return 1;
}

static int subframe(Flac* f, int32_t* out, int depth, int block) {
    if (take(f, 1)) return 0;
    const int type = (int)take(f, 6);
    int wasted = 0;
    if (take(f, 1)) wasted = (int)unary(f) + 1;
    depth -= wasted;
    if (depth < 1 || f->failed) return 0;
    if (type == 0) {
        const int32_t value = takeSigned(f, depth);
        for (int i = 0; i < block; i++) out[i] = value;
    } else if (type == 1) {
        for (int i = 0; i < block; i++) out[i] = takeSigned(f, depth);
    } else if (type >= 8 && type <= 12) {
        const int order = type - 8;
        if (order > block) return 0;
        for (int i = 0; i < order; i++) out[i] = takeSigned(f, depth);
        if (!residual(f, out, block, order)) return 0;
        for (int i = order; i < block; i++) {
            int64_t sum = 0;
            if (order == 1) sum = out[i - 1];
            else if (order == 2) sum = 2 * (int64_t)out[i - 1] - out[i - 2];
            else if (order == 3) sum = 3 * (int64_t)out[i - 1] - 3 * (int64_t)out[i - 2] + out[i - 3];
            else if (order == 4) sum = 4 * (int64_t)out[i - 1] - 6 * (int64_t)out[i - 2] + 4 * (int64_t)out[i - 3] - out[i - 4];
            out[i] = (int32_t)(sum + out[i]);
        }
    } else if (type >= 32) {
        const int order = type - 31;
        int32_t factors[32];
        if (order > block) return 0;
        for (int i = 0; i < order; i++) out[i] = takeSigned(f, depth);
        const int precision = (int)take(f, 4) + 1, shift = takeSigned(f, 5);
        if (precision == 16 || shift < 0) return 0;
        for (int i = 0; i < order; i++) factors[i] = takeSigned(f, precision);
        if (!residual(f, out, block, order)) return 0;
        for (int i = order; i < block; i++) {
            int64_t sum = 0;
            for (int j = 0; j < order; j++) sum += (int64_t)factors[j] * out[i - 1 - j];
            out[i] = (int32_t)((sum >> shift) + out[i]);
        }
    } else {
        return 0;
    }
    if (wasted)
        for (int i = 0; i < block; i++) out[i] = (int32_t)((uint32_t)out[i] << wasted);
    return !f->failed;
}

static int body(Flac* f, const Header* h) {
    for (int c = 0; c < f->channels; c++) {
        const int side = (h->mode == 8 && c == 1) || (h->mode == 9 && c == 0) || (h->mode == 10 && c == 1);
        if (!subframe(f, f->work + (c < 2 ? c : 2) * FLAC_BLOCK, f->depth + side, h->block)) return 0;
    }
    take(f, f->bits & 7);
    const size_t end = f->at - (size_t)(f->bits / 8);
    const uint16_t crc = crc16(f->crc, f->buffer + f->crcAt, end - f->crcAt);
    f->crcAt = end;
    if (take(f, 16) != crc || f->failed) return 0;
    int32_t *a = f->work, *b = f->work + FLAC_BLOCK;
    if (h->mode == 8) {
        for (int i = 0; i < h->block; i++) b[i] = a[i] - b[i];
    } else if (h->mode == 9) {
        for (int i = 0; i < h->block; i++) a[i] += b[i];
    } else if (h->mode == 10) {
        for (int i = 0; i < h->block; i++) {
            const int32_t side = b[i], middle = (int32_t)((uint32_t)a[i] << 1) | (side & 1);
            a[i] = (middle + side) >> 1;
            b[i] = (middle - side) >> 1;
        }
    }
    f->frames = h->block;
    f->next = 0;
    f->first = h->first;
    return 1;
}

static int block(Flac* f) {
    Header h;
    if (f->total && f->first + (uint64_t)f->frames >= f->total) return 0;
    const uint64_t at = place(f);
    if (at >= f->size || (!header(f, &h) && !find(f, &h, at + 1, f->size))) return 0;
    while (!body(f, &h))
        if (!find(f, &h, h.at + 1, f->size)) return 0;
    return 1;
}

static uint32_t littleEndian(Flac* f) {
    const uint32_t a = take(f, 8), b = take(f, 8), c = take(f, 8);
    return a | b << 8 | c << 16 | take(f, 8) << 24;
}

static int sameKey(const char* key, const char* wanted) {
    for (; *wanted; key++, wanted++) {
        const char c = *key >= 'a' && *key <= 'z' ? (char)(*key - 32) : *key;
        if (c != *wanted) return 0;
    }
    return *key == 0;
}

static void comments(Flac* f, uint64_t end, FlacTags* tags) {
    const uint32_t vendor = littleEndian(f);
    if (place(f) + vendor > end) return;
    go(f, place(f) + vendor);
    for (uint32_t left = littleEndian(f); left > 0 && !f->failed; left--) {
        const uint32_t bytes = littleEndian(f);
        const uint64_t after = place(f) + bytes;
        if (f->failed || after > end) return;
        char key[16];
        size_t n = 0;
        int named = 0;
        while (place(f) < after && n < sizeof(key)) {
            const char c = (char)take(f, 8);
            if (c == '=') {
                key[n] = 0;
                named = 1;
                break;
            }
            key[n++] = c;
        }
        char* to = !named ? NULL
                   : sameKey(key, "TITLE") ? tags->title
                   : sameKey(key, "ARTIST") ? tags->artist
                   : sameKey(key, "ALBUM") ? tags->album : NULL;
        if (to && !to[0]) {
            size_t k = 0;
            while (place(f) < after && k + 1 < FLAC_TEXT) to[k++] = (char)take(f, 8);
            to[k] = 0;
        }
        go(f, after);
    }
}

static void picture(Flac* f, uint64_t end, FlacTags* tags) {
    const uint32_t kind = take(f, 32);
    const uint32_t mime = take(f, 32);
    if (place(f) + mime > end) return;
    go(f, place(f) + mime);
    const uint32_t about = take(f, 32);
    if (place(f) + about > end) return;
    go(f, place(f) + about + 16);
    const uint32_t bytes = take(f, 32);
    if (f->failed || !bytes || place(f) + bytes > end) return;
    if (!tags->artLength || kind == 3) {
        tags->artOffset = place(f);
        tags->artLength = bytes;
    }
}

int flacOpen(Flac* f, FlacRead read, FlacSeek seek, void* user, uint64_t size, int32_t* work, FlacTags* tags) {
    memset(f, 0, sizeof(*f));
    memset(tags, 0, sizeof(*tags));
    f->read = read;
    f->seek = seek;
    f->user = user;
    f->size = size;
    f->work = work;
    if (take(f, 24) == 0x494433) {
        take(f, 16);
        const uint32_t flags = take(f, 8);
        uint32_t bytes = 0;
        for (int i = 0; i < 4; i++) bytes = bytes << 7 | (take(f, 8) & 0x7F);
        go(f, 10 + (uint64_t)bytes + (flags & 0x10 ? 10 : 0));
    } else {
        go(f, 0);
    }
    if (take(f, 32) != 0x664C6143) return 0;
    for (int last = 0; !last;) {
        last = (int)take(f, 1);
        const uint32_t type = take(f, 7), bytes = take(f, 24);
        const uint64_t end = place(f) + bytes;
        if (f->failed || end > size) return 0;
        if (type == 0 && bytes >= 34) {
            take(f, 16);
            f->maxBlock = (int)take(f, 16);
            take(f, 24);
            take(f, 24);
            f->hz = (int)take(f, 20);
            f->channels = (int)take(f, 3) + 1;
            f->depth = (int)take(f, 5) + 1;
            f->total = (uint64_t)take(f, 4) << 32;
            f->total |= take(f, 32);
        } else if (type == 4) {
            comments(f, end, tags);
        } else if (type == 6) {
            picture(f, end, tags);
        }
        go(f, end);
    }
    f->audioAt = place(f);
    if (f->maxBlock < 16) f->maxBlock = FLAC_BLOCK - 1;
    return f->hz > 0 && f->depth >= 4 && f->depth <= 24;
}

int flacNext(Flac* f, int16_t out[2]) {
    if (f->next >= f->frames && !block(f)) return 0;
    for (int c = 0; c < 2; c++) {
        int32_t value = f->work[(f->channels > 1 ? c : 0) * FLAC_BLOCK + f->next];
        if (f->depth > 16) {
            value = (value + (1 << (f->depth - 17))) >> (f->depth - 16);
            if (value > 32767) value = 32767;
        } else {
            value *= 1 << (16 - f->depth);
        }
        out[c] = (int16_t)value;
    }
    f->next++;
    return 1;
}

int flacGo(Flac* f, uint64_t frame) {
    uint64_t low = f->audioAt, high = f->size;
    while (high - low > FLAC_BUFFER) {
        const uint64_t middle = low + (high - low) / 2;
        Header h;
        if (find(f, &h, middle, high) && h.first <= frame) low = h.at;
        else high = middle;
    }
    go(f, low);
    f->frames = f->next = 0;
    f->first = 0;
    while (block(f)) {
        if (f->first + (uint64_t)f->frames > frame) {
            f->next = frame > f->first ? (int)(frame - f->first) : 0;
            return 1;
        }
        f->next = f->frames;
    }
    return 0;
}
