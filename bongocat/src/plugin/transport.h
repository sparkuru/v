#ifndef BONGO_CAT_PLUGIN_TRANSPORT_H
#define BONGO_CAT_PLUGIN_TRANSPORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct PluginTransport PluginTransport;

/* Bind loopback first. Publish the returned handle before run starts callbacks.
 * Callbacks are serialized on a single I/O thread. Return false to disconnect.
 * Connection IDs are nonzero and never reused during a listener's lifetime. */
PluginTransport *plugin_transport_start(void *ctx,
    bool (*message)(void *, uint64_t, const char *, size_t),
    void (*closed)(void *, uint64_t), uint16_t *port);
bool plugin_transport_run(PluginTransport *transport);

/* Thread-safe, asynchronous. Text is copied before returning. */
void plugin_transport_send(PluginTransport *transport, uint64_t id, const char *text);
void plugin_transport_close(PluginTransport *transport, uint64_t id);

/* Owner thread only, after all other callers except callbacks have stopped.
 * Joins the I/O thread. Destroy protocol state separately after stop returns. */
void plugin_transport_stop(PluginTransport *transport);

#ifdef __cplusplus
}
#endif
#endif
