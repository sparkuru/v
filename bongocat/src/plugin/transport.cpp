#include "transport.h"

#include <boost/asio.hpp>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/websocket.hpp>

#include <atomic>
#include <chrono>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>

namespace net = boost::asio;
namespace beast = boost::beast;
namespace http = beast::http;
namespace ws = beast::websocket;
using tcp = net::ip::tcp;
using Error = boost::system::error_code;

namespace {
constexpr size_t max_message = 8192;
constexpr size_t max_pending = 32;
constexpr size_t max_clients = 16;
struct Client;
}

struct PluginTransport {
    net::io_context io{1};
    tcp::acceptor listener{io, {net::ip::address_v4::loopback(), 0}, false};
    std::thread thread;
    void *context;
    bool (*message)(void *, uint64_t, const char *, size_t);
    void (*closed)(void *, uint64_t);
    uint64_t next_id = 1;

    // Only the registry is shared. All sockets and buffers belong to io.
    std::mutex mutex;
    std::unordered_map<uint64_t, std::shared_ptr<Client>> clients;
    void accept();
};

namespace {
struct Client : std::enable_shared_from_this<Client> {
    PluginTransport &server;
    const uint64_t id;
    ws::stream<tcp::socket, false> socket;
    net::steady_timer deadline;
    // Beast needs one spare byte to parse a final empty continuation at the limit.
    beast::flat_buffer input{max_message + 1};
    http::request_parser<http::empty_body> request;
    std::deque<std::string> output;
    std::atomic<bool> closing{false};
    std::atomic<size_t> pending{0};
    bool received = false;

    Client(PluginTransport &owner, tcp::socket peer)
        : server(owner), id(owner.next_id++), socket(std::move(peer)), deadline(owner.io) {}

    void finish() {
        closing = true;
        {
            std::lock_guard<std::mutex> lock(server.mutex);
            if (!server.clients.erase(id)) return;
        }
        deadline.cancel();
        Error ignored;
        socket.next_layer().close(ignored);
        if (received) server.closed(server.context, id);
    }

    void arm_deadline() {
        deadline.expires_after(std::chrono::seconds(5));
        deadline.async_wait([self = shared_from_this()](Error ec) {
            if (!ec) self->finish();
        });
    }

    void start() {
        arm_deadline();
        request.header_limit(max_message);
        request.body_limit(0);
        http::async_read(socket.next_layer(), input, request,
            [self = shared_from_this()](Error ec, size_t) {
                const auto &req = self->request.get();
                if (ec || self->input.size() || req.target() != "/plugin" ||
                    req.count(http::field::origin) || !ws::is_upgrade(req))
                    return self->finish();
                self->socket.read_message_max(max_message);
                self->socket.async_accept(req, [self](Error error) {
                    if (error) return self->finish();
                    self->arm_deadline();
                    self->read();
                });
            });
    }

    void read() {
        socket.async_read(input, [self = shared_from_this()](Error ec, size_t count) {
            if (ec || self->closing || !self->socket.got_text()) return self->finish();
            if (!self->received) {
                self->deadline.cancel();
                self->received = true;
            }
            const auto *payload = static_cast<const char *>(self->input.data().data());
            if (!self->server.message(self->server.context, self->id, payload, count))
                return self->finish();
            self->input.consume(count);
            if (!self->closing) self->read();
        });
    }

    void write() {
        socket.text(true);
        socket.async_write(net::buffer(output.front()),
            [self = shared_from_this()](Error ec, size_t) {
                if (ec || self->closing) return self->finish();
                self->output.pop_front();
                --self->pending;
                if (!self->output.empty()) self->write();
            });
    }

    void disconnect() {
        if (!closing.exchange(true))
            net::post(server.io, [self = shared_from_this()] { self->finish(); });
    }
};
}

void PluginTransport::accept() {
    listener.async_accept([this](Error ec, tcp::socket peer) {
        if (!ec) {
            std::shared_ptr<Client> client;
            {
                std::lock_guard<std::mutex> lock(mutex);
                if (clients.size() < max_clients) {
                    client = std::make_shared<Client>(*this, std::move(peer));
                    clients.emplace(client->id, client);
                }
            }
            if (client) client->start();
        }
        if (listener.is_open()) accept();
    });
}

PluginTransport *plugin_transport_start(void *ctx,
    bool (*message)(void *, uint64_t, const char *, size_t),
    void (*closed)(void *, uint64_t), uint16_t *port) {
    if (!message || !closed || !port) return nullptr;
    try {
        auto server = std::make_unique<PluginTransport>();
        server->context = ctx;
        server->message = message;
        server->closed = closed;
        *port = server->listener.local_endpoint().port();
        return server.release();
    } catch (...) {
        return nullptr;
    }
}

bool plugin_transport_run(PluginTransport *server) {
    if (!server || server->thread.joinable()) return false;
    try {
        server->accept();
        server->thread = std::thread([server] {
            try {
                server->io.run();
            } catch (...) {
                server->io.stop();
            }
        });
        return true;
    } catch (...) {
        return false;
    }
}

void plugin_transport_send(PluginTransport *server, uint64_t id, const char *text) {
    if (!server || !text) return;
    std::lock_guard<std::mutex> lock(server->mutex);
    auto found = server->clients.find(id);
    if (found == server->clients.end()) return;
    auto client = found->second;
    if (client->closing) return;
    // Count posted tasks too, so a producer cannot overrun the I/O thread.
    if (client->pending.fetch_add(1) >= max_pending || std::strlen(text) > max_message)
        return client->disconnect();
    net::post(server->io, [client, copy = std::string(text)]() mutable {
        if (client->closing) return;
        client->output.emplace_back(std::move(copy));
        if (client->output.size() == 1) client->write();
    });
}

void plugin_transport_close(PluginTransport *server, uint64_t id) {
    if (!server) return;
    std::lock_guard<std::mutex> lock(server->mutex);
    auto found = server->clients.find(id);
    if (found != server->clients.end()) found->second->disconnect();
}

void plugin_transport_stop(PluginTransport *server) {
    if (!server) return;
    server->io.stop();
    if (server->thread.joinable()) server->thread.join();
    delete server;
}
