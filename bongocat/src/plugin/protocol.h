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
bool plugin_protocol_pair_scoped(PluginProtocol *protocol, int slot, const char *token,
    uint64_t now_ms, bool stats, bool control);
bool plugin_protocol_pair_bubbles(PluginProtocol *protocol, int slot, const char *token,
    uint64_t now_ms);
/* After drain, pass visibility and a 481-byte buffer. next_ms is an absolute
 * monotonic deadline or zero. A false result hides the bubble. */
bool plugin_protocol_bubble(PluginProtocol *protocol, uint64_t now_ms, bool visible,
    char *text, size_t capacity, uint64_t *next_ms);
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
/* Clear on each model publication. Only names in the public snapshot qualify. */
void plugin_protocol_allow_expression(PluginProtocol *protocol, const char *name);
/* Tick every 500 ms on the main thread. Only subscribers receive aggregate data.
 * Query the winning lease after draining. TTL starts at receipt, not dispatch. */
void plugin_protocol_tick(PluginProtocol *protocol, uint64_t now_ms,
    double keyboard_kps, double mouse_cps, uint64_t idle_ms);
bool plugin_protocol_expression(PluginProtocol *protocol, uint64_t now_ms,
    char *name, size_t capacity);
bool plugin_protocol_drain(PluginProtocol *protocol); /* true if work remains */

#ifdef __cplusplus
}
#endif
#endif
