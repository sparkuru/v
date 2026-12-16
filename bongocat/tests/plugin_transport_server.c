#include "plugin/transport.h"

#include <stdio.h>
#include <string.h>

static PluginTransport *server;

static bool echo(void *ctx, uint64_t id, const char *data, size_t count) {
    (void)ctx;
    if (count > 8192) return false;
    char copy[8193];
    memcpy(copy, data, count);
    copy[count] = 0;
    if (strcmp(copy, "revoke") == 0) {
        plugin_transport_close(server, id);
    } else if (strcmp(copy, "overflow") == 0) {
        for (int n = 0; n < 33; ++n) plugin_transport_send(server, id, "test");
    } else {
        plugin_transport_send(server, id, copy);
    }
    return true;
}

static void closed(void *ctx, uint64_t id) {
    (void)ctx;
    (void)id;
}

int main(void) {
    uint16_t port;
    server = plugin_transport_start(NULL, echo, closed, &port);
    if (!server || !plugin_transport_run(server)) return 1;
    printf("%u\n", (unsigned)port);
    fflush(stdout);
    (void)getchar();
    plugin_transport_stop(server);
    return 0;
}
