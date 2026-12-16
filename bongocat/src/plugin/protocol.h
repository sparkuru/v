#ifndef BONGO_CAT_PLUGIN_PROTOCOL_H
#define BONGO_CAT_PLUGIN_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct PluginProtocol PluginProtocol;

/* Callbacks enqueue or copy before returning. They must never block on I/O or
 * reenter the protocol. Stop and join the transport before destroying it. */
PluginProtocol *plugin_protocol_create(void *context,
    void (*send)(void *, uint64_t, const char *), void (*close)(void *, uint64_t));
void plugin_protocol_destroy(PluginProtocol *protocol);

/* Use the same monotonic clock for the UI and the transport. Slots 0 and 1
 * hold a single pending credential or one connected client each. */
bool plugin_protocol_pair(PluginProtocol *protocol, int slot, const char *token, uint64_t now_ms);
void plugin_protocol_revoke(PluginProtocol *protocol, int slot);
int plugin_protocol_status(PluginProtocol *protocol, int slot, uint64_t now_ms); /* 0 free, 1 pending, 2 paired */

/* Nonzero connection ids are unique for the transport lifetime. The transport
 * enforces a 5 s first-message deadline. On false close, on true wake SDL. */
bool plugin_protocol_receive(PluginProtocol *protocol, uint64_t id, const char *data, size_t len,
    uint64_t now_ms);
void plugin_protocol_close(PluginProtocol *protocol, uint64_t id);

/* Main thread. Publish a new snapshot on model replacement or unload.
 * Supply only public, unlocked names. No model pointers are retained. */
void plugin_protocol_model(PluginProtocol *protocol, bool loaded, const char *const *expressions,
    size_t expression_count, const char *const *motions, size_t motion_count);
bool plugin_protocol_drain(PluginProtocol *protocol); /* true if work remains */

#ifdef __cplusplus
}
#endif
#endif
