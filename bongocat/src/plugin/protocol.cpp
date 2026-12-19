#include "protocol_bubbles.h"

struct PluginProtocol {
    void *context;
    void (*send)(void *, uint64_t, const char *);
    void (*close)(void *, uint64_t);
    std::mutex mutex;
    Slot slots[slot_count];
    BubbleQueue bubbles;
    int next = 0;
    uint64_t order = 0;
    uint64_t generation = 0;
    bool loaded = false;
    char permitted[64][256]{};
    size_t permitted_count = 0;

    bool permits(const char *name) const {
        for (size_t i = 0; i < permitted_count; ++i)
            if (std::strcmp(name, permitted[i]) == 0) return true;
        return false;
    }
    std::unique_ptr<char, decltype(&std::free)> model{nullptr, std::free};

    bool hello(uint64_t connection, yyjson_val *root, uint64_t now) {
        auto *version = yyjson_obj_get(root, "version");
        if (yyjson_obj_size(root) != 3 || !yyjson_equals_str(yyjson_obj_get(root, "op"), "hello")
            || !yyjson_is_uint(version) || yyjson_get_uint(version) != 1) return false;
        auto *token = yyjson_obj_get(root, "token");
        for (auto &slot : slots) {
            slot.expire(now);
            if (!slot.token[0] || !yyjson_equals_str(token, slot.token)) continue;
            std::memset(slot.token, 0, sizeof slot.token);
            slot.connection = connection;
            char response[128];
            std::snprintf(response, sizeof response,
                R"({"ok":true,"version":1,"permissions":["model.read"%s%s%s]})",
                slot.stats ? R"(,"input.stats")" : "",
                slot.control ? R"(,"expression.set")" : "",
                slot.bubbles ? R"(,"bubble.show")" : "");
            send(context, connection, response);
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
        Request request;
        request.id = id;
        request.generation = generation;
        size_t fields = yyjson_obj_size(root);
        if (yyjson_equals_str(op, "bubble.show") || yyjson_equals_str(op, "bubble.clear")) {
            if (!slot.bubbles) return error(slot, id, "forbidden");
            if (!bubble_request(root, request, yyjson_equals_str(op, "bubble.show"), now))
                return error(slot, id, "invalid_request");
        } else if (yyjson_equals_str(op, "subscribe")) {
            if (!slot.stats) return error(slot, id, "forbidden");
            if (fields != 3 || !yyjson_equals_str(yyjson_obj_get(root, "event"), "input.stats"))
                return error(slot, id, "invalid_request");
            request.op = Op::Subscribe;
        } else if (yyjson_equals_str(op, "expression.set") || yyjson_equals_str(op, "expression.clear")) {
            if (!slot.control) return error(slot, id, "forbidden");
            bool set = yyjson_equals_str(op, "expression.set");
            auto *gen = yyjson_obj_get(root, "generation");
            if (!yyjson_is_uint(gen) || fields != (set ? 5u : 3u))
                return error(slot, id, "invalid_request");
            request.generation = yyjson_get_uint(gen);
            if (request.generation != generation) return error(slot, id, "stale_model");
            request.op = set ? Op::Set : Op::Clear;
            if (set) {
                auto *name = yyjson_obj_get(root, "name");
                auto *ttl = yyjson_obj_get(root, "ttl_ms");
                auto *text = yyjson_get_str(name);
                if (!text || !*text || yyjson_get_len(name) >= sizeof request.name
                    || std::strlen(text) != yyjson_get_len(name) || !yyjson_is_uint(ttl)
                    || !yyjson_get_uint(ttl) || yyjson_get_uint(ttl) > 5000)
                    return error(slot, id, "invalid_request");
                std::memcpy(request.name, text, yyjson_get_len(name) + 1);
                request.ttl = yyjson_get_uint(ttl);
                request.received = now;
                request.order = ++order;
            }
        } else if (restricted(op)) return error(slot, id, "forbidden");
        else if (!yyjson_equals_str(op, "model.info") || fields != 2)
            return error(slot, id, "invalid_request");
        if (slot.count == max_requests) return error(slot, id, "busy");
        slot.queue[(slot.head + slot.count) % max_requests] = request;
        ++slot.count;
    }

    void reply(Slot &slot) {
        auto request = slot.queue[slot.head];
        slot.queue[slot.head] = {};
        slot.head = (slot.head + 1) % max_requests;
        --slot.count;
        if ((request.op == Op::Info || request.op == Op::Set || request.op == Op::Clear)
            && request.generation != generation)
            return error(slot, request.id, "stale_model");
        if (request.op != Op::Info) {
            if (request.op == Op::Subscribe) slot.subscribed = true;
            else if (request.op == Op::Show) bubbles.push(slot.connection, request);
            else if (request.op == Op::Dismiss) bubbles.clear(slot.connection);
            else if (request.op == Op::Clear) slot.lease = {};
            else {
                if (!loaded) return error(slot, request.id, "no_model");
                if (!model) return error(slot, request.id, "busy");
                if (!permits(request.name))
                    return error(slot, request.id, "unsupported");
                slot.lease = request;
            }
            char response[96];
            std::snprintf(response, sizeof response, R"({"id":"%)" PRIu64 R"(","ok":true%s})",
                request.id, request.op == Op::Show ? R"(,"data":{"state":"queued"})" :
                request.op == Op::Set ? R"(,"data":{"state":"active"})" : "");
            return send(context, slot.connection, response);
        }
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
    return plugin_protocol_pair_scoped(p, index, token, now, false, false);
}

static bool pair_slot(PluginProtocol *p, int index, const char *token,
    uint64_t now, bool stats, bool control, bool bubbles) {
    if (!p || index < 0 || index >= slot_count || !token || !*token
        || std::strlen(token) >= sizeof p->slots[0].token) return false;
    std::lock_guard<std::mutex> lock(p->mutex);
    for (auto &slot : p->slots) {
        slot.expire(now);
        if (std::strcmp(slot.token, token) == 0) return false;
    }
    Slot &slot = p->slots[index];
    if (slot.connection) return false;
    slot.bubbles = bubbles;
    slot.stats = stats;
    slot.control = control;
    slot.issued = now;
    std::memcpy(slot.token, token, std::strlen(token) + 1);
    return true;
}

bool plugin_protocol_pair_scoped(PluginProtocol *p, int index, const char *token,
    uint64_t now, bool stats, bool control) {
    return pair_slot(p, index, token, now, stats, control, false);
}

bool plugin_protocol_pair_bubbles(PluginProtocol *p, int index, const char *token, uint64_t now) {
    return pair_slot(p, index, token, now, false, false, true);
}

bool plugin_protocol_bubble(PluginProtocol *p, uint64_t now, bool visible,
    char *text, size_t capacity, uint64_t *next) {
    if (next) *next = 0;
    if (!text || !capacity) return false;
    *text = 0;
    if (!p) return false;
    std::lock_guard<std::mutex> lock(p->mutex);
    return p->bubbles.poll(now, visible, text, capacity, next);
}

void plugin_protocol_revoke(PluginProtocol *p, int index) {
    if (!p || index < 0 || index >= slot_count) return;
    std::lock_guard<std::mutex> lock(p->mutex);
    uint64_t connection = p->slots[index].connection;
    p->bubbles.clear(connection);
    p->slots[index] = Slot{};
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
    p->bubbles.clear(id);
    for (auto &slot : p->slots)
        if (slot.connection == id) slot = Slot{};
}

void plugin_protocol_model(PluginProtocol *p, bool loaded, const char *const *expressions,
    size_t expression_count, const char *const *motions, size_t motion_count) {
    if (!p) return;
    std::lock_guard<std::mutex> lock(p->mutex);
    ++p->generation;
    p->permitted_count = 0;
    for (auto &slot : p->slots) slot.lease = {};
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

void plugin_protocol_tick(PluginProtocol *p, uint64_t, double kps, double cps, uint64_t idle) {
    if (!p) return;
    std::lock_guard<std::mutex> lock(p->mutex);
    char event[192];
    // JSON number formatting must not depend on the process locale.
    char keys[32], clicks[32];
    auto a = std::to_chars(keys, keys + sizeof keys, kps);
    auto b = std::to_chars(clicks, clicks + sizeof clicks, cps);
    if (a.ec != std::errc{} || b.ec != std::errc{}) return;
    std::snprintf(event, sizeof event,
        R"({"event":"input.stats","window_ms":5000,"keyboard_kps":%.*s,"mouse_cps":%.*s,"idle_ms":%)" PRIu64 "}",
        int(a.ptr - keys), keys, int(b.ptr - clicks), clicks, idle);
    for (auto &slot : p->slots)
        if (slot.subscribed) p->send(p->context, slot.connection, event);
}

bool plugin_protocol_expression(PluginProtocol *p, uint64_t now, char *name, size_t capacity) {
    if (!name || !capacity) return false;
    name[0] = 0;
    if (!p) return false;
    std::lock_guard<std::mutex> lock(p->mutex);
    const Request *best = nullptr;
    for (auto &slot : p->slots) {
        auto &lease = slot.lease;
        if (!lease.ttl || now < lease.received) continue;
        if (now - lease.received >= lease.ttl) lease = {};
        else if (!best || lease.order > best->order) best = &lease;
    }
    if (!best || std::strlen(best->name) >= capacity) return false;
    std::memcpy(name, best->name, std::strlen(best->name) + 1);
    return true;
}

void plugin_protocol_allow_expression(PluginProtocol *p, const char *name) {
    if (!p || !name || !*name || std::strlen(name) >= sizeof p->permitted[0]) return;
    std::lock_guard<std::mutex> lock(p->mutex);
    if (!p->model || p->permitted_count >= 64 || p->permits(name)
        || !expression_available(p->model.get(), name)) return;
    std::memcpy(p->permitted[p->permitted_count++], name, std::strlen(name) + 1);
}
