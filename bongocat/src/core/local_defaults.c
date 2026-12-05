#include "bongo_cat/config.h"

#include <string.h>

void bongo_cat_config_apply_local_defaults(BongoCatConfig *config) {
#ifdef BONGO_CAT_HAS_HYW_DEFAULT
    if (!config || config->local_defaults_initialized) return;
    config->local_defaults_initialized = true;
    if (strcmp(config->current_model, "standard") != 0) return;
    memcpy(config->current_model, "hyw_mirror", sizeof("hyw_mirror"));
    config->current_mode = BONGO_CAT_MODE_STANDARD;
    config->model.mirror = false;
    config->model.mouse_mirror = true;
    if (config->window.width == 612 && config->window.height == 354 &&
        config->window.scale_percent == 100.0f) {
        config->window.width = 1224;
        config->window.height = 708;
        config->window.scale_percent = 200.0f;
    }
#else
    (void)config;
#endif
}
