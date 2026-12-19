#include "test.h"
#include "../src/plugin/protocol.h"

#include <string>
#include <vector>

int bongo_cat_test_failures;

namespace {
struct Message {
    uint64_t peer;
    std::string text;
};

struct Fixture {
    std::vector<Message> messages;
    std::vector<uint64_t> closed;
    PluginProtocol *protocol = plugin_protocol_create(this,
        [](void *ctx, uint64_t id, const char *text) {
            static_cast<Fixture *>(ctx)->messages.push_back({id, text});
        },
        [](void *ctx, uint64_t id) { static_cast<Fixture *>(ctx)->closed.push_back(id); });

    ~Fixture() { plugin_protocol_destroy(protocol); }

    bool receive(uint64_t peer, const std::string &text, uint64_t now = 100) {
        return plugin_protocol_receive(protocol, peer, text.data(), text.size(), now);
    }

    void query(uint64_t peer, int sequence, uint64_t now = 100) {
        const auto request = R"({"op":"model.info","id":")" + std::to_string(sequence) + "\"}";
        CHECK(receive(peer, request, now));
    }

    void expect(uint64_t peer, const std::string &text) {
        CHECK(!messages.empty() && messages.back().peer == peer
            && messages.back().text.find(text) != std::string::npos);
    }

    void connect() {
        CHECK(plugin_protocol_pair(protocol, 0, "A", 0));
        CHECK(plugin_protocol_pair(protocol, 1, "B", 0));
        CHECK(receive(1, R"({"op":"hello","version":1,"token":"A"})"));
        expect(1, R"("permissions":["model.read"])");
        CHECK(receive(2, R"({"op":"hello","version":1,"token":"B"})"));
        messages.clear();
    }
};

void scoped_access() {
    Fixture f;
    CHECK(plugin_protocol_pair_scoped(f.protocol, 0, "A", 0, true, false));
    CHECK(plugin_protocol_pair_scoped(f.protocol, 1, "B", 0, false, true));
    const char *hello_a = R"({"op":"hello","version":1,"token":"A"})";
    const char *hello_b = R"({"op":"hello","version":1,"token":"B"})";
    CHECK(f.receive(1, hello_a));
    f.expect(1, R"(["model.read","input.stats"])");
    CHECK(f.receive(2, hello_b));
    f.expect(2, R"(["model.read","expression.set"])");
    const char *subscribe = R"({"id":"1","op":"subscribe","event":"input.stats"})";
    CHECK(f.receive(2, subscribe));
    f.expect(2, "forbidden");
    CHECK(f.receive(1, subscribe));
    CHECK(!plugin_protocol_drain(f.protocol));
    f.messages.clear();
    plugin_protocol_tick(f.protocol, 500, 2.4, 1, 200);
    CHECK(f.messages.size() == 1);
    f.expect(1, R"({"event":"input.stats","window_ms":5000,"keyboard_kps":2.4,"mouse_cps":1,"idle_ms":200})");
    const char *clear = R"({"id":"2","op":"expression.clear","generation":0})";
    CHECK(f.receive(1, clear, 600));
    f.expect(1, "forbidden");
    plugin_protocol_revoke(f.protocol, 0);
    f.messages.clear();
    plugin_protocol_tick(f.protocol, 1000, 0, 0, 700);
    CHECK(f.messages.empty());
}

void leases() {
    Fixture f;
    for (int i = 0; i < 2; ++i) {
        CHECK(plugin_protocol_pair_scoped(f.protocol, i, i ? "B" : "A", 0, true, true));
        const char *hello = i ? R"({"op":"hello","version":1,"token":"B"})"
                              : R"({"op":"hello","version":1,"token":"A"})";
        CHECK(f.receive(i+1, hello));
    }
    const char *faces[] = {"focus", "sleep", "blocked"};
    plugin_protocol_model(f.protocol, true, faces, 3, nullptr, 0);
    plugin_protocol_allow_expression(f.protocol, "focus");
    plugin_protocol_allow_expression(f.protocol, "sleep");
    plugin_protocol_allow_expression(f.protocol, "unknown");
    auto set = [&](int peer, int id, const char *name, int ttl, int generation = 1) {
        std::string command = R"({"op":"expression.set","id":")" + std::to_string(id)
            + "\",\"generation\":" + std::to_string(generation) + ",\"name\":\"" + name
            + "\",\"ttl_ms\":" + std::to_string(ttl) + "}";
        CHECK(f.receive(peer, command, 100 + id));
    };
    char name[256];
    auto active = [&](uint64_t now) {
        bool present = plugin_protocol_expression(f.protocol, now, name, sizeof name);
        CHECK(present == (name[0] != 0));
        return std::string(name);
    };
    set(1, 1, "blocked", 1000);
    CHECK(!plugin_protocol_drain(f.protocol));
    f.expect(1, "unsupported");
    set(1, 2, "unknown", 1000);
    CHECK(!plugin_protocol_drain(f.protocol));
    f.expect(1, "unsupported");
    set(1, 3, "focus", 5001);
    f.expect(1, "invalid_request");
    set(1, 4, "focus", 0);
    f.expect(1, "invalid_request");
    set(1, 5, "focus", 1500);
    set(2, 6, "sleep", 500);
    CHECK(!plugin_protocol_drain(f.protocol));
    CHECK(active(605) == "sleep");
    CHECK(active(606) == "focus");
    CHECK(active(1605).empty());
    set(2, 1600, "sleep", 500);
    set(1, 1601, "focus", 500);
    CHECK(!plugin_protocol_drain(f.protocol));
    CHECK(active(1710) == "focus");
    const char *clear = R"({"id":"1602","op":"expression.clear","generation":1})";
    CHECK(f.receive(1, clear, 1711));
    CHECK(!plugin_protocol_drain(f.protocol));
    CHECK(active(1712) == "sleep");
    plugin_protocol_close(f.protocol, 2);
    CHECK(active(1713).empty());
    set(1, 1700, "focus", 500);
    CHECK(!plugin_protocol_drain(f.protocol));
    CHECK(active(1800) == "focus");
    set(1, 1701, "focus", 500);
    plugin_protocol_model(f.protocol, true, faces, 3, nullptr, 0);
    CHECK(!plugin_protocol_drain(f.protocol));
    f.expect(1, "stale_model");
    CHECK(active(1801).empty());
    set(1, 1702, "focus", 500, 2);
    CHECK(!plugin_protocol_drain(f.protocol));
    f.expect(1, "unsupported");
    plugin_protocol_allow_expression(f.protocol, "focus");
    set(1, 1703, "focus", 500, 2);
    CHECK(!plugin_protocol_drain(f.protocol));
    CHECK(active(1803) == "focus");
    plugin_protocol_revoke(f.protocol, 0);
    CHECK(active(1804).empty());
}
void pairing() {
    Fixture f;
    const char *hello = R"({"op":"hello","version":1,"token":"A"})";
    CHECK(!f.receive(10, hello));
    CHECK(plugin_protocol_pair(f.protocol, 0, "A", 1));
    CHECK(!plugin_protocol_pair(f.protocol, 1, "A", 1));
    CHECK(plugin_protocol_status(f.protocol, 0, 60000) == 1);
    CHECK(!f.receive(11, hello, 60001));
    CHECK(plugin_protocol_status(f.protocol, 0, 60001) == 0);
    CHECK(plugin_protocol_pair(f.protocol, 0, "A", 60002));
    CHECK(!f.receive(12, R"({"op":"hello","version":2,"token":"A"})", 60003));
    CHECK(!f.receive(13, R"({"op":"hello","version":1,"token":"A\u0000"})", 60003));
    CHECK(f.receive(14, hello, 60003));
    CHECK(!f.receive(15, hello, 60004));
    CHECK(plugin_protocol_status(f.protocol, 0, 60006) == 2);
    plugin_protocol_close(f.protocol, 14);
    CHECK(!f.receive(16, hello, 60007));
    CHECK(plugin_protocol_status(f.protocol, 0, 60007) == 0);
}

void requests() {
    Fixture f;
    f.connect();
    CHECK(f.receive(1, R"({"id":"1","op":"expression.set"})"));
    f.expect(1, "forbidden");
    f.query(1, 1);
    f.expect(1, "invalid_request");
    CHECK(f.receive(1, R"({"id":"2","op":"model.info","extra":true})"));
    f.expect(1, "invalid_request");
    CHECK(f.receive(1, R"({"id":"18446744073709551616","op":"model.info"})"));
    f.expect(1, "invalid_request");
    CHECK(f.receive(1, R"({"id":"18446744073709551615","op":"model.info"})"));
    CHECK(!plugin_protocol_drain(f.protocol));
    f.expect(1, R"({"id":"18446744073709551615","ok":false,"error":"no_model"})");
    CHECK(!f.receive(2, std::string(8193, ' ')));
    CHECK(!f.receive(2, "{"));
}

void model_changes() {
    Fixture f;
    f.connect();
    f.query(2, 1);
    const char *faces[] = {"focus", "private/name", "a\"b"};
    const char *motions[] = {"idle"};
    plugin_protocol_model(f.protocol, true, faces, 3, motions, 1);
    CHECK(f.messages.size() == 2);
    f.expect(2, R"({"event":"model.changed","generation":1})");
    CHECK(!plugin_protocol_drain(f.protocol));
    f.expect(2, "stale_model");
    f.query(2, 2);
    CHECK(!plugin_protocol_drain(f.protocol));
    f.expect(2, R"({"id":"2","ok":true,"data":{"generation":1,"expressions":["focus","a\"b"],"motions":["idle"]}})");
    plugin_protocol_model(f.protocol, false, nullptr, 0, nullptr, 0);
    f.query(1, 1);
    CHECK(!plugin_protocol_drain(f.protocol));
    f.expect(1, "no_model");
}

void limits_and_isolation() {
    Fixture f;
    f.connect();
    for (int i = 1; i <= 20; ++i) f.query(1, i);
    CHECK(f.messages.empty());
    f.query(1, 21, 1099);
    f.expect(1, "rate_limited");
    for (int i = 22; i <= 33; ++i) f.query(1, i, 1100);
    CHECK(f.messages.size() == 1);
    f.query(1, 34, 1100);
    f.expect(1, "busy");
    for (int i = 1; i <= 5; ++i) f.query(2, i, 1100);
    f.messages.clear();
    CHECK(plugin_protocol_drain(f.protocol));
    CHECK(f.messages.size() == 8);
    for (size_t i = 0; i < f.messages.size(); ++i) CHECK(f.messages[i].peer == 1 + i % 2);
    plugin_protocol_revoke(f.protocol, 0);
    CHECK(f.closed.size() == 1 && f.closed[0] == 1);
    CHECK(!plugin_protocol_drain(f.protocol));
    CHECK(f.messages.size() == 9);
    f.expect(2, R"("id":"5")");
    CHECK(plugin_protocol_pair(f.protocol, 0, "C", 1200));
    CHECK(f.receive(3, R"({"op":"hello","version":1,"token":"C"})", 1200));
    plugin_protocol_close(f.protocol, 1);
    CHECK(plugin_protocol_status(f.protocol, 0, 1201) == 2);
    f.query(3, 1, 1201);
    plugin_protocol_close(f.protocol, 3);
    CHECK(!plugin_protocol_drain(f.protocol));
    CHECK(f.messages.size() == 10);
}
} // namespace

int main() {
    pairing();
    scoped_access();
    leases();
    requests();
    model_changes();
    limits_and_isolation();
    return bongo_cat_test_failures ? 1 : 0;
}
