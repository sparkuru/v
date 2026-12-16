/* Diagnostic backend harness. stdin drives main-thread actions, stdout is
 * a private pipe to the test client and must never be captured as a log. */
#include "../src/runtime/plugin.h"
#include <SDL3/SDL.h>
#include <stdio.h>

static BongoCatApp app;

static bool load_standard(void) {
    BongoCatError error = {0};
    bongo_cat_models_init(&app.models);
    if (bongo_cat_models_scan(&app.models, "resources/assets/models", true, &error)
        != BONGO_CAT_OK) return false;
    const BongoCatModelEntry *model = bongo_cat_models_find(&app.models, "standard");
    if (!model || bongo_cat_behaviors_load(&app.behaviors, model, &error) != BONGO_CAT_OK)
        return false;
    app.live2d = bongo_cat_live2d_create("resources/assets", &error);
    if (!app.live2d || bongo_cat_live2d_load(app.live2d, model->directory,
            model->setting_file, true, NULL, &error) != BONGO_CAT_OK) return false;
    SDL_strlcpy(app.loaded_model, model->id, sizeof(app.loaded_model));
    bongo_plugin_model_changed(&app);
    return true;
}

int main(void) {
    if (!SDL_Init(SDL_INIT_EVENTS)) return 1;
    app.platform.wake_event_type = SDL_RegisterEvents(1);
    if (bongo_plugin_port(&app) || !bongo_plugin_enable(&app, true)) return 2;
    printf("%u\n", (unsigned)bongo_plugin_port(&app));
    for (int i = 0; i < 2; ++i) {
        const char *token = NULL;
        if (!bongo_plugin_pair(&app, i) ||
            bongo_plugin_status(&app, i, &token, NULL) != 1) return 3;
        puts(token);
    }
    fflush(stdout);
    int command;
    while ((command = getchar()) != EOF) {
        if (command == 'p') {
            SDL_Event event;
            do {
                if (!SDL_WaitEventTimeout(&event, 2000)) return 4;
            } while (event.type != app.platform.wake_event_type);
            bongo_plugin_update(&app);
        } else if (command == 'm') {
            if (!load_standard()) return 5;
        } else if (command == 'r') {
            bongo_plugin_revoke(&app, 0);
        } else return 6;
    }
    bongo_plugin_enable(&app, false);
    bongo_cat_live2d_destroy(app.live2d);
    SDL_Quit();
    return bongo_plugin_port(&app) != 0;
}
