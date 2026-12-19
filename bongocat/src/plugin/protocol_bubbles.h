#pragma once
#include "protocol_internal.h"

namespace {
// yyjson's strict reader already validates UTF-8, including escaped surrogates.
bool bubble_request(yyjson_val *root, Request &r, bool show, uint64_t now) {
    r.op = show ? Op::Show : Op::Dismiss;
    if (!show) return yyjson_obj_size(root) == 2;
    auto *text = yyjson_obj_get(root, "text");
    auto *ttl = yyjson_obj_get(root, "ttl_ms");
    if (yyjson_obj_size(root) != 4 || !yyjson_is_str(text) || !yyjson_is_uint(ttl))
        return false;
    r.ttl = yyjson_get_uint(ttl);
    size_t length = yyjson_get_len(text);
    if (r.ttl < 1000 || r.ttl > 10000 || length >= sizeof r.text) return false;
    auto *s = reinterpret_cast<const unsigned char *>(yyjson_get_str(text));
    bool content = false;
    size_t points = 0;
    for (size_t i = 0; i < length;) {
        unsigned c = s[i++];
        int extra = c < 128 ? 0 : c < 224 ? 1 : c < 240 ? 2 : 3;
        if (extra) c &= 0x7f >> (extra + 1);
        while (extra--) c = (c << 6) | (s[i++] & 63);
        if (++points > 120 || c < 32 || (c >= 127 && c <= 159)
            || (c >= 0x2028 && c <= 0x202e) || (c >= 0x2066 && c <= 0x2069)) return false;
        if (c != 32 && c != 160 && c != 0x1680 && !(c >= 0x2000 && c <= 0x200f)
            && c != 0x202f && c != 0x205f && c != 0x2060 && c != 0x3000 && c != 0xfeff)
            content = true;
    }
    if (!content) return false;
    r.received = now;
    std::memcpy(r.text, s, length + 1);
    return true;
}

struct BubbleQueue {
    struct Item {
        uint64_t owner, received, ttl;
        char text[481];
    };
    Item items[4]{};
    size_t count = 0;
    uint64_t until = 0;

    void remove(size_t i) {
        if (!i) until = 0;
        for (; i + 1 < count; ++i) items[i] = items[i + 1];
        items[--count] = {};
    }

    void clear(uint64_t owner) {
        for (size_t i = count; i > 0; --i)
            if (items[i - 1].owner == owner) remove(i - 1);
    }

    void expire(uint64_t now) {
        if (until && now >= until) remove(0);
        for (size_t i = count; i > (until ? 1u : 0u); --i) {
            auto received = items[i - 1].received;
            if (now >= received && now - received > 10000) remove(i - 1);
        }
    }

    void push(uint64_t owner, const Request &r) {
        expire(r.received);
        // Reserve the first item for presentation even within one drain batch.
        if (count == 4) remove(1);
        auto &item = items[count++];
        item = {owner, r.received, r.ttl, {}};
        std::memcpy(item.text, r.text, sizeof item.text);
    }

    bool poll(uint64_t now, bool visible, char *text, size_t capacity, uint64_t *next) {
        expire(now);
        bool render = visible && count && std::strlen(items[0].text) < capacity;
        if (render) {
            if (!until) until = now + items[0].ttl;
            std::memcpy(text, items[0].text, std::strlen(items[0].text) + 1);
        } else if (!until && count > 3) remove(0);
        if (next) {
            *next = until;
            for (size_t i = until ? 1 : 0; i < count; ++i) {
                uint64_t expiry = items[i].received + 10001;
                if (!*next || expiry < *next) *next = expiry;
            }
        }
        return render;
    }
};
}
