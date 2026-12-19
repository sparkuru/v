#pragma once

#include "protocol.h"

#include <yyjson.h>

#include <charconv>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <new>

namespace {
constexpr size_t max_message = 8192;
constexpr size_t max_requests = 32;
constexpr size_t rate = 20;
constexpr int slot_count = 2;

enum class Op { Info, Subscribe, Set, Clear, Show, Dismiss };

struct Request {
    uint64_t id = 0, generation = 0;
    Op op = Op::Info;
    uint64_t received = 0, ttl = 0, order = 0;
    char name[256]{};
    char text[481]{};
};

struct Slot {
    Slot() {}
    char token[129]{};
    bool bubbles = false, stats = false, control = false, subscribed = false;
    Request lease{};
    uint64_t issued = 0;
    uint64_t connection = 0;
    uint64_t last_id = 0;
    uint64_t timestamps[rate]{};
    size_t seen = 0;
    Request queue[max_requests]{};
    size_t head = 0, count = 0;

    void expire(uint64_t now) {
        if (token[0] && now >= issued && now - issued >= 60000) *this = Slot{};
    }

    bool admit(uint64_t now) {
        // The oldest of the previous 20 requests determines the rolling window.
        size_t index = seen % rate;
        if (seen >= rate && (now < timestamps[index] || now - timestamps[index] < 1000))
            return false;
        timestamps[index] = now;
        ++seen;
        return true;
    }
};

uint64_t request_id(yyjson_val *value) {
    const char *s = yyjson_get_str(value);
    size_t length = yyjson_get_len(value);
    if (!s || !length || length > 20 || *s == '0') return 0;
    uint64_t id = 0;
    auto result = std::from_chars(s, s + length, id);
    return result.ec == std::errc{} && result.ptr == s + length ? id : 0;
}

bool expression_available(const char *snapshot, const char *name) {
    std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> doc(
        yyjson_read(snapshot, std::strlen(snapshot), 0), yyjson_doc_free);
    if (!doc) return false;
    auto *names = yyjson_obj_get(yyjson_doc_get_root(doc.get()), "expressions");
    size_t i, count;
    yyjson_val *value;
    yyjson_arr_foreach(names, i, count, value)
        if (yyjson_equals_str(value, name)) return true;
    return false;
}

bool restricted(yyjson_val *op) {
    return yyjson_equals_str(op, "expression.set") || yyjson_equals_str(op, "expression.clear")
        || yyjson_equals_str(op, "motion.play") || yyjson_equals_str(op, "subscribe")
        || yyjson_equals_str(op, "bubble.show") || yyjson_equals_str(op, "bubble.clear");
}

bool add_names(yyjson_mut_doc *doc, yyjson_mut_val *root, const char *field,
    const char *const *names, size_t count) {
    auto *array = yyjson_mut_obj_add_arr(doc, root, field);
    if (!array) return false;
    for (size_t i = 0; i < count; ++i) {
        const char *name = names[i];
        if (!name || !*name || std::strpbrk(name, "/\\:")) continue;
        if (!yyjson_mut_arr_add_str(doc, array, name)) return false;
    }
    return true;
}

char *snapshot(uint64_t generation, const char *const *expressions, size_t expression_count,
    const char *const *motions, size_t motion_count) {
    std::unique_ptr<yyjson_mut_doc, decltype(&yyjson_mut_doc_free)> doc(
        yyjson_mut_doc_new(nullptr), yyjson_mut_doc_free);
    if (!doc) return nullptr;
    auto *root = yyjson_mut_obj(doc.get());
    if (!root || !yyjson_mut_obj_add_uint(doc.get(), root, "generation", generation)
        || !add_names(doc.get(), root, "expressions", expressions, expression_count)
        || !add_names(doc.get(), root, "motions", motions, motion_count)) return nullptr;
    yyjson_mut_doc_set_root(doc.get(), root);
    return yyjson_mut_write(doc.get(), 0, nullptr);
}
} // namespace
