#include "test.h"
#include "../src/plugin/protocol.h"
#include <string>

int bongo_cat_test_failures;

namespace {
struct Host {
    std::string last;
    uint64_t serial = 0, next = 0;
    PluginProtocol *p = plugin_protocol_create(this,
        [](void *ctx, uint64_t, const char *s) { static_cast<Host *>(ctx)->last = s; },
        [](void *, uint64_t) {});
    ~Host() { plugin_protocol_destroy(p); }

    bool send(uint64_t id, std::string json, uint64_t now) {
        return plugin_protocol_receive(p, id, json.data(), json.size(), now);
    }

    void pair(int slot, uint64_t id, bool bubbles = true) {
        std::string token = std::to_string(id);
        CHECK(bubbles ? plugin_protocol_pair_bubbles(p, slot, token.c_str(), 0)
                      : plugin_protocol_pair(p, slot, token.c_str(), 0));
        CHECK(send(id, "{\"op\":\"hello\",\"version\":1,\"token\":\"" + token + "\"}", 0));
        CHECK((last.find("bubble.show") != std::string::npos) == bubbles);
        CHECK(last.find("expression.set") == std::string::npos);
        CHECK(last.find("input.stats") == std::string::npos);
    }

    void show(uint64_t peer, const std::string &s, uint64_t now = 100, unsigned ttl = 1000) {
        CHECK(send(peer, "{\"op\":\"bubble.show\",\"id\":\"" + std::to_string(++serial)
            + "\",\"text\":\"" + s + "\",\"ttl_ms\":" + std::to_string(ttl) + "}", now));
    }

    std::string poll(uint64_t now, bool visible = true) {
        while (plugin_protocol_drain(p)) {}
        char text[481] = "old";
        bool result = plugin_protocol_bubble(p, now, visible, text, sizeof text, &next);
        CHECK(result == (*text != 0));
        return text;
    }
};

void limits() {
    Host h;
    h.pair(0, 1, false);
    h.show(1, "blocked");
    CHECK(h.last.find("forbidden") != std::string::npos);
    h.pair(1, 2);
    const std::string emoji = "\xf0\x9f\x8c\x99";
    std::string max;
    for (int i = 0; i < 120; ++i) max += emoji;
    for (std::string bad : {"", " ", "\\u3000", "a\\n", "\\u0000", "\\u0085", "\\u202e"}) {
        h.last.clear();
        h.show(2, bad);
        CHECK(h.last.find("invalid_request") != std::string::npos);
    }
    h.show(2, max + "a");
    h.show(2, "short", 100, 999);
    h.show(2, "long", 100, 10001);
    CHECK(h.poll(100).empty());
    h.show(2, max, 100, 10000);
    CHECK(h.poll(110, false).empty());
    CHECK(h.poll(200) == max && h.next == 10200);
    CHECK(h.last.find("queued") != std::string::npos);
    CHECK(h.poll(10199) == max);
    CHECK(h.poll(10200).empty() && !h.next);
    CHECK(!h.send(2, "{\"text\":\"\xc0\xaf\"}", 10200));
}

void queue() {
    Host h;
    h.pair(0, 1);
    for (auto text : {"a", "b", "c", "d", "e"}) h.show(1, text);
    CHECK(h.poll(200) == "a");
    CHECK(h.poll(1200) == "c");
    CHECK(h.poll(2200) == "d");
    CHECK(h.poll(3200) == "e");
    CHECK(h.poll(4200).empty());
    h.show(1, "stale", 5000);
    CHECK(h.poll(5000, false).empty() && h.next == 15001);
    CHECK(h.poll(15001).empty());
}

void isolation() {
    Host h;
    h.pair(0, 1);
    h.pair(1, 2);
    h.show(1, "active");
    CHECK(h.poll(100) == "active");
    h.show(1, "waiting");
    h.show(2, "other");
    CHECK(h.poll(101) == "active");
    CHECK(h.send(1, "{\"id\":\"" + std::to_string(++h.serial) + "\",\"op\":\"bubble.clear\"}", 110));
    CHECK(h.poll(110) == "other");
    h.show(1, "new", 120);
    CHECK(h.poll(120) == "other");
    plugin_protocol_close(h.p, 2);
    CHECK(h.poll(130) == "new");
    plugin_protocol_revoke(h.p, 0);
    CHECK(h.poll(131).empty());
}
}

int main() {
    limits();
    queue();
    isolation();
    return bongo_cat_test_failures != 0;
}
