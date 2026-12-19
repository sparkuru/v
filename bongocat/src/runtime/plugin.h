#ifndef BONGO_CAT_RUNTIME_PLUGIN_H
#define BONGO_CAT_RUNTIME_PLUGIN_H
#include "bongo_cat/app.h"

/* All calls belong to the SDL main thread. Tokens are borrowed until the
 * next status change. Slots 0 and 1 are independently revocable. */
bool bongo_plugin_enable(BongoCatApp *app, bool enabled);
uint16_t bongo_plugin_port(BongoCatApp *app);
bool bongo_plugin_pair(BongoCatApp *app, int slot);
int bongo_plugin_status(BongoCatApp *app, int slot, const char **token, int *seconds);
void bongo_plugin_revoke(BongoCatApp *app, int slot);
void bongo_plugin_model_changed(BongoCatApp *app);
int bongo_plugin_wait(const BongoCatApp *app, int timeout);
int *bongo_plugin_permissions(BongoCatApp *app, int slot);
void bongo_plugin_update(BongoCatApp *app);
#endif
