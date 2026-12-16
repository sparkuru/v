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
    requests();
    model_changes();
    limits_and_isolation();
    return bongo_cat_test_failures ? 1 : 0;
}
