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

struct Request {
    uint64_t id, generation;
};

struct Slot {
    char token[129]{};
    uint64_t issued = 0;
    uint64_t connection = 0;
    uint64_t last_id = 0;
    uint64_t timestamps[rate]{};
    size_t seen = 0;
    Request queue[max_requests]{};
    size_t head = 0, count = 0;

    void expire(uint64_t now) {
        if (token[0] && now >= issued && now - issued >= 60000) *this = {};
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

struct PluginProtocol {
    void *context;
    void (*send)(void *, uint64_t, const char *);
    void (*close)(void *, uint64_t);
    std::mutex mutex;
    Slot slots[slot_count];
    int next = 0;
    uint64_t generation = 0;
    bool loaded = false;
    std::unique_ptr<char, decltype(&std::free)> model{nullptr, std::free};

    bool hello(uint64_t connection, yyjson_val *root, uint64_t now) {
        auto *version = yyjson_obj_get(root, "version");
        if (yyjson_obj_size(root) != 3 || !yyjson_equals_str(yyjson_obj_get(root, "op"), "hello")
            || !yyjson_is_uint(version) || yyjson_get_uint(version) != 1) return false;
        auto *token = yyjson_obj_get(root, "token");
        for (auto &slot : slots) {
            slot.expire(now);
            if (!slot.token[0] || !yyjson_equals_str(token, slot.token)) continue;
            slot = {};
            slot.connection = connection;
            send(context, connection, R"({"ok":true,"version":1,"permissions":["model.read"]})");
            return true;
        }
        return false;
    }

    void error(const Slot &slot, uint64_t id, const char *reason) {
        char response[128];
        if (id)
            std::snprintf(response, sizeof response,
                R"({"id":"%)" PRIu64 R"(","ok":false,"error":"%s"})", id, reason);
        else
            std::snprintf(response, sizeof response, R"({"ok":false,"error":"%s"})", reason);
        send(context, slot.connection, response);
    }

    void enqueue(Slot &slot, yyjson_val *root, uint64_t now) {
        auto id = request_id(yyjson_obj_get(root, "id"));
        auto *op = yyjson_obj_get(root, "op");
        bool allowed = slot.admit(now);
        if (!id || id <= slot.last_id) return error(slot, id, "invalid_request");
        slot.last_id = id;
        if (!allowed) return error(slot, id, "rate_limited");
        if (restricted(op)) return error(slot, id, "forbidden");
        if (!yyjson_equals_str(op, "model.info") || yyjson_obj_size(root) != 2)
            return error(slot, id, "invalid_request");
        if (slot.count == max_requests) return error(slot, id, "busy");
        slot.queue[(slot.head + slot.count) % max_requests] = {id, generation};
        ++slot.count;
    }

    void reply(Slot &slot) {
        auto request = slot.queue[slot.head];
        slot.head = (slot.head + 1) % max_requests;
        --slot.count;
        if (request.generation != generation) return error(slot, request.id, "stale_model");
        if (!loaded) return error(slot, request.id, "no_model");
        if (!model) return error(slot, request.id, "busy");
        char response[max_message + 1];
        int size = std::snprintf(response, sizeof response,
            R"({"id":"%)" PRIu64 R"(","ok":true,"data":%s})", request.id, model.get());
        if (size < 0 || static_cast<size_t>(size) > max_message)
            return error(slot, request.id, "response_too_large");
        send(context, slot.connection, response);
    }
};

PluginProtocol *plugin_protocol_create(void *context, void (*send)(void *, uint64_t, const char *),
    void (*close)(void *, uint64_t)) {
    if (!send || !close) return nullptr;
    auto *p = new (std::nothrow) PluginProtocol;
    if (p) {
        p->context = context;
        p->send = send;
        p->close = close;
    }
    return p;
}

void plugin_protocol_destroy(PluginProtocol *p) { delete p; }

bool plugin_protocol_pair(PluginProtocol *p, int index, const char *token, uint64_t now) {
    if (!p || index < 0 || index >= slot_count || !token || !*token
        || std::strlen(token) >= sizeof p->slots[0].token) return false;
    std::lock_guard<std::mutex> lock(p->mutex);
    for (auto &slot : p->slots) {
        slot.expire(now);
        if (std::strcmp(slot.token, token) == 0) return false;
    }
    Slot &slot = p->slots[index];
    if (slot.connection) return false;
    slot.issued = now;
    std::memcpy(slot.token, token, std::strlen(token) + 1);
    return true;
}

void plugin_protocol_revoke(PluginProtocol *p, int index) {
    if (!p || index < 0 || index >= slot_count) return;
    std::lock_guard<std::mutex> lock(p->mutex);
    uint64_t connection = p->slots[index].connection;
    p->slots[index] = {};
    if (connection) p->close(p->context, connection);
}

int plugin_protocol_status(PluginProtocol *p, int index, uint64_t now) {
    if (!p || index < 0 || index >= slot_count) return 0;
    std::lock_guard<std::mutex> lock(p->mutex);
    Slot &slot = p->slots[index];
    slot.expire(now);
    return slot.connection ? 2 : slot.token[0] ? 1 : 0;
}

bool plugin_protocol_receive(PluginProtocol *p, uint64_t id, const char *data, size_t len,
    uint64_t now) {
    if (!p || !id || !data || !len || len > max_message) return false;
    std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> doc(
        yyjson_read(data, len, 0), yyjson_doc_free);
    if (!doc) return false;
    auto *root = yyjson_doc_get_root(doc.get());
    std::lock_guard<std::mutex> lock(p->mutex);
    for (auto &slot : p->slots) {
        if (slot.connection != id) continue;
        p->enqueue(slot, root, now);
        return true;
    }
    return p->hello(id, root, now);
}

void plugin_protocol_close(PluginProtocol *p, uint64_t id) {
    if (!p || !id) return;
    std::lock_guard<std::mutex> lock(p->mutex);
    for (auto &slot : p->slots)
        if (slot.connection == id) slot = {};
}

void plugin_protocol_model(PluginProtocol *p, bool loaded, const char *const *expressions,
    size_t expression_count, const char *const *motions, size_t motion_count) {
    if (!p) return;
    std::lock_guard<std::mutex> lock(p->mutex);
    ++p->generation;
    p->loaded = loaded;
    p->model.reset(loaded ? snapshot(p->generation, expressions, expression_count, motions,
        motion_count) : nullptr);
    char event[96];
    std::snprintf(event, sizeof event, R"({"event":"model.changed","generation":%)" PRIu64 "}",
        p->generation);
    for (const auto &slot : p->slots)
        if (slot.connection) p->send(p->context, slot.connection, event);
}

bool plugin_protocol_drain(PluginProtocol *p) {
    if (!p) return false;
    std::lock_guard<std::mutex> lock(p->mutex);
    for (int budget = 8, idle = 0; budget && idle < slot_count;) {
        Slot &slot = p->slots[p->next];
        p->next = (p->next + 1) % slot_count;
        if (!slot.count) {
            ++idle;
            continue;
        }
        p->reply(slot);
        idle = 0;
        --budget;
    }
    for (auto &slot : p->slots)
        if (slot.count) return true;
    return false;
}
