#include "plugin.h"
#include "../plugin/protocol.h"
#include "../plugin/transport.h"
#include "bongo_cat/preferences.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#endif

typedef struct BongoPlugin {
    PluginTransport *transport;
    PluginProtocol *protocol;
    uint16_t port;
    uint32_t wake_event;
    char tokens[2][33];
    uint64_t expiry[2];
    int last_status[2], last_seconds[2];
} BongoPlugin;

static void wake(BongoPlugin *plugin) {
    SDL_Event event = {0};
    event.type = plugin->wake_event;
    SDL_PushEvent(&event);
}

static bool message(void *ctx, uint64_t id, const char *data, size_t size) {
    BongoPlugin *plugin = ctx;
    if (!plugin_protocol_receive(plugin->protocol, id, data, size, SDL_GetTicks()))
        return false;
    wake(plugin);
    return true;
}

static void disconnected(void *ctx, uint64_t id) {
    BongoPlugin *plugin = ctx;
    plugin_protocol_close(plugin->protocol, id);
    wake(plugin);
}

static void reply(void *ctx, uint64_t id, const char *text) {
    plugin_transport_send(((BongoPlugin *)ctx)->transport, id, text);
}

static void disconnect_client(void *ctx, uint64_t id) {
    plugin_transport_close(((BongoPlugin *)ctx)->transport, id);
}

void bongo_plugin_model_changed(BongoCatApp *app) {
    if (!app->plugin) return;
    const char *expressions[BONGO_CAT_BEHAVIOR_CAP], *motions[BONGO_CAT_BEHAVIOR_CAP];
    size_t ne = 0, nm = 0;
    bool loaded = app->loaded_model[0] && bongo_cat_live2d_ready(app->live2d);
    for (size_t i = 0; loaded && i < app->behaviors.count; ++i) {
        const BongoCatBehaviorEntry *entry = &app->behaviors.entries[i];
        if (!entry->label[0] || strpbrk(entry->label, "/\\:")) continue;
        if (entry->kind == BONGO_CAT_BEHAVIOR_EXPRESSION)
            expressions[ne++] = entry->label;
        if (entry->kind != BONGO_CAT_BEHAVIOR_MOTION) continue;
        size_t n = strlen(entry->group);
        if (n >= 5 && !strcmp(entry->group + n - 5, "_lock")) continue;
        motions[nm++] = entry->label;
    }
    plugin_protocol_model(app->plugin->protocol, loaded, expressions, ne, motions, nm);
}

bool bongo_plugin_enable(BongoCatApp *app, bool enabled) {
    BongoPlugin *plugin = app->plugin;
    if (enabled == (plugin != NULL)) return true;
    if (enabled) {
        plugin = calloc(1, sizeof(*plugin));
        if (!plugin) return false;
        plugin->wake_event = app->platform.wake_event_type;
        plugin->protocol = plugin_protocol_create(plugin, reply, disconnect_client);
        if (plugin->protocol)
            plugin->transport = plugin_transport_start(plugin, message, disconnected, &plugin->port);
        if (plugin->transport) {
            app->plugin = plugin;
            bongo_plugin_model_changed(app);
            if (plugin_transport_run(plugin->transport)) return true;
        }
    }
    app->plugin = NULL;
    if (plugin->transport) plugin_transport_stop(plugin->transport);
    if (plugin->protocol) plugin_protocol_destroy(plugin->protocol);
    memset(plugin->tokens, 0, sizeof(plugin->tokens));
    free(plugin);
    return !enabled;
}

uint16_t bongo_plugin_port(BongoCatApp *app) {
    return app->plugin ? app->plugin->port : 0;
}

static bool random_token(char out[33]) {
    unsigned char bytes[16];
#ifdef _WIN32
    if (BCryptGenRandom(NULL, bytes, sizeof(bytes), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0)
        return false;
#else
    FILE *random = fopen("/dev/urandom", "rb");
    if (!random) return false;
    size_t count = fread(bytes, 1, sizeof(bytes), random);
    fclose(random);
    if (count != sizeof(bytes)) return false;
#endif
    static const char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < sizeof(bytes); ++i) {
        out[2*i] = digits[bytes[i] >> 4];
        out[2*i+1] = digits[bytes[i] & 15];
    }
    out[32] = 0;
    return true;
}

bool bongo_plugin_pair(BongoCatApp *app, int slot) {
    BongoPlugin *plugin = app->plugin;
    if (!plugin || slot < 0 || slot > 1) return false;
    char token[33];
    if (!random_token(token)) return false;
    uint64_t now = SDL_GetTicks();
    if (!plugin_protocol_pair(plugin->protocol, slot, token, now)) return false;
    memcpy(plugin->tokens[slot], token, sizeof(token));
    plugin->expiry[slot] = now + 60000;
    return true;
}

int bongo_plugin_status(BongoCatApp *app, int slot, const char **token, int *seconds) {
    BongoPlugin *plugin = app->plugin;
    if (token) *token = NULL;
    if (seconds) *seconds = 0;
    if (!plugin || slot < 0 || slot > 1) return 0;
    uint64_t now = SDL_GetTicks();
    int state = plugin_protocol_status(plugin->protocol, slot, now);
    if (state == 1) {
        if (token) *token = plugin->tokens[slot];
        if (seconds) *seconds = (int)((plugin->expiry[slot] - now + 999) / 1000);
    } else {
        memset(plugin->tokens[slot], 0, sizeof(plugin->tokens[slot]));
    }
    return state;
}

void bongo_plugin_revoke(BongoCatApp *app, int slot) {
    if (!app->plugin || slot < 0 || slot > 1) return;
    plugin_protocol_revoke(app->plugin->protocol, slot);
    memset(app->plugin->tokens[slot], 0, sizeof(app->plugin->tokens[slot]));
}

void bongo_plugin_update(BongoCatApp *app) {
    BongoPlugin *plugin = app->plugin;
    if (!plugin) return;
    if (plugin_protocol_drain(plugin->protocol)) wake(plugin);
    for (int slot = 0; slot < 2; ++slot) {
        int seconds;
        int status = bongo_plugin_status(app, slot, NULL, &seconds);
        if (status == plugin->last_status[slot] && seconds == plugin->last_seconds[slot])
            continue;
        plugin->last_status[slot] = status;
        plugin->last_seconds[slot] = seconds;
        if (app->preferences) bongo_cat_preferences_invalidate(app->preferences);
    }
}
