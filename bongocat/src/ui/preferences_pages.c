#include "preferences_internal.h"
#include "preferences_theme.h"
#include "preferences_widgets.h"
#include "ui_backend.h"
#include "preferences_notice.h"
#include "bongo_cat/audio.h"
#include "bongo_cat/i18n.h"
#include "bongo_cat/preferences.h"
#include "bongo_cat/tray.h"
#include "../runtime/plugin.h"
#include "../runtime/runtime.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static const char *tr(BongoCatApp *app, const char *key, const char *fallback) {
    return bongo_cat_i18n_get(app->i18n, key, fallback);
}

static void section_gap(struct nk_context *context, float pixels) {
    context->current->layout->at_y += pixels;
}

void bongo_cat_preferences_page_cat(BongoCatApp *app, struct nk_context *context) {
    BongoCatModelOptions *model = &app->config.model;
    BongoCatWindowOptions *window = &app->config.window;
    bongo_cat_pref_section(context, tr(app, "pages.preference.cat.labels.windowSettings",
        "Window Settings"));
    if (bongo_cat_pref_toggle(context, "pass-through", tr(app,
        "composables.useAppMenu.labels.passThrough", "Pass Through"), "",
        &window->pass_through)) {
        bongo_cat_window_mark_hit_dirty(app);
        bongo_cat_window_sync_click_through(app);
    }
    if (bongo_cat_pref_toggle(context, "always-top", tr(app,
        "composables.useAppMenu.labels.alwaysOnTop", "Always on Top"), "",
        &window->always_on_top)) {
        bongo_cat_platform_set_always_on_top(&app->platform, window->always_on_top);
        bongo_cat_window_mark_hit_dirty(app);
        bongo_cat_window_sync_click_through(app);
    }
    if (bongo_cat_pref_toggle(context, "keep-in-screen", tr(app,
        "pages.preference.cat.labels.keepInScreen", "Keep on Screen"), "",
        &window->keep_in_screen) && window->keep_in_screen)
        bongo_cat_window_clamp_to_display(app);
    float old_scale = window->scale_percent;
    bongo_cat_pref_float(context, "window-size", tr(app,
        "pages.preference.cat.labels.windowSize", "Window Size"), tr(app,
        "composables.useAppMenu.labels.wheelSizeHint", "Wheel: resize"),
        10.0f, &window->scale_percent, 500.0f, 1.0f,
        BONGO_CAT_DEFAULT_WINDOW_SCALE_PERCENT);
    if (old_scale != window->scale_percent && old_scale > 0.0f) {
        float requested_scale = window->scale_percent;
        window->scale_percent = old_scale;
        bongo_cat_window_cancel_wheel_animation(app);
        bongo_cat_window_set_scale(app, requested_scale);
    }
    float old_opacity = window->opacity_percent;
    bongo_cat_pref_slider(context, "opacity", tr(app,
        "pages.preference.cat.labels.opacity", "Opacity"), tr(app,
        "composables.useAppMenu.labels.wheelOpacityHint", "Ctrl+Wheel: opacity"),
        10.0f, &window->opacity_percent, 100.0f, 1.0f,
        BONGO_CAT_DEFAULT_WINDOW_OPACITY_PERCENT);
    if (old_opacity != window->opacity_percent) bongo_cat_window_cancel_wheel_animation(app);
    if (old_opacity != window->opacity_percent && !app->hover_hidden)
        bongo_cat_platform_set_opacity(&app->platform,
            window->opacity_percent / 100.0f);

    section_gap(context, 10);
    bongo_cat_pref_section(context, tr(app, "pages.preference.cat.labels.modelSettings",
        "Model Settings"));
    if (bongo_cat_pref_toggle(context, "mirror", tr(app,
        "pages.preference.cat.labels.mirrorMode", "Mirror Mode"), "",
        &model->mirror)) {
        app->model_pointer_anchor_ready = false;
        app->dirty = true;
    }
    if (bongo_cat_pref_toggle(context, "mouse-mirror", tr(app,
        "pages.preference.cat.labels.mouseMirror", "Mouse Mirror"), "",
        &model->mouse_mirror)) {
        app->pointer_known = false;
        app->dirty = true;
    }
    if (bongo_cat_pref_toggle(context, "mouse-centered", tr(app,
        "pages.preference.cat.labels.mouseCentered", "Mouse Centered on Desktop Pet"),
        "", &model->mouse_centered)) {
        bongo_cat_app_reset_pointer_tracking(app);
    }
    if (bongo_cat_pref_toggle(context, "ignore-mouse", tr(app,
        "pages.preference.cat.labels.ignoreMouse", "Ignore Mouse Events"), "",
        &model->ignore_mouse)) {
        app->pointer_known = false;
        app->dirty = true;
    }
    bongo_cat_pref_float(context, "release-delay", tr(app,
        "pages.preference.cat.labels.autoReleaseDelay", "Auto Release Delay"), "",
        .05f, &model->auto_release_seconds, 30.0f, .05f,
        BONGO_CAT_DEFAULT_AUTO_RELEASE_SECONDS);
    bongo_cat_pref_int(context, "max-fps", tr(app,
        "pages.preference.cat.labels.maxFPS", "Max Frame Rate"), "",
        1, &model->max_fps, 240, 1, BONGO_CAT_DEFAULT_MAX_FPS);
}

static void update_autostart(BongoCatApp *app, bool old_value) {
    BongoCatError error = {0};
    if (bongo_cat_platform_set_autostart(app->config.app.autostart, &error) == BONGO_CAT_OK) return;
    app->config.app.autostart = old_value;
    SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", error.message);
    bongo_cat_preferences_notice_show(app, error.message, true);
}

static bool plugin_code(struct nk_context *context, const char *code,
    const char *copy_label) {
    const struct nk_user_font *font = bongo_cat_ui_caption_font(context);
    const float width = nk_window_get_content_region(context).w;
    const float text = font->width(font->userdata, font->height,
        code, nk_strlen(code)) + 16.0f;
    const float button = 146.0f;
    const bool stacked = width < text + context->style.window.spacing.x + button;
    if (stacked) nk_layout_row_dynamic(context, 36, 1);
    else {
        nk_layout_row_begin(context, NK_STATIC, 36, 2);
        nk_layout_row_push(context, width - button - context->style.window.spacing.x);
    }
    nk_style_push_font(context, font);
    nk_label(context, code, NK_TEXT_LEFT);
    nk_style_pop_font(context);
    if (!stacked) nk_layout_row_push(context, button);
    bool copied = bongo_cat_pref_secondary_button(context, copy_label);
    if (!stacked) nk_layout_row_end(context);
    return copied;
}

static void plugin_slot(BongoCatApp *app, struct nk_context *context, int slot) {
    const char *token = NULL;
    int seconds = 0;
    int state = bongo_plugin_status(app, slot, &token, &seconds);
    const char *action = tr(app, "native.plugins.pair", "Pair");
    const char *detail = "";
    char title[80], countdown[96];
    snprintf(title, sizeof(title), "%s %d",
        tr(app, "native.plugins.slot", "Plugin"), slot + 1);
    int *scope = bongo_plugin_permissions(app, slot);
    if (!scope) return;
    const char *choices[] = {
        tr(app, "native.plugins.modelOnly", "Model only"),
        tr(app, "native.plugins.stats", "Input rates"),
        tr(app, "native.plugins.face", "Expressions"),
        tr(app, "native.plugins.activity", "Rates + expressions"),
#ifdef _WIN32
        tr(app, "native.plugins.bubbles", "Text bubbles"),
#endif
    };
    if (!state) {
        *scope = bongo_cat_pref_combo(context, slot ? "scope-2" : "scope-1",
            title, "", choices, (int)SDL_arraysize(choices), *scope);
    }
    if (state == 1) {
        action = tr(app, "native.plugins.cancel", "Cancel");
        snprintf(countdown, sizeof(countdown), "%s %d s",
            tr(app, "native.plugins.remaining", "Time left"), seconds);
        detail = countdown;
    } else if (state == 2) {
        action = tr(app, "native.plugins.revoke", "Revoke");
        detail = tr(app, "native.plugins.connected", "Connected");
    }
    char label[192];
    snprintf(label, sizeof(label), "%s  %s", title, choices[*scope]);
    if (bongo_cat_pref_button(context, slot ? "plugin-2" : "plugin-1",
            state ? label : choices[*scope], detail, action)) {
        if (state) bongo_plugin_revoke(app, slot);
        else if (!bongo_plugin_pair(app, slot))
            bongo_cat_preferences_notice_show(app, tr(app,
                "native.plugins.pairError", "Could not create a pairing code"), true);
        bongo_cat_preferences_invalidate(app->preferences);
        return;
    }
    if (state == 1 && token && plugin_code(context, token,
            tr(app, "native.plugins.copy", "Copy code"))) {
        bool copied = SDL_SetClipboardText(token);
        bongo_cat_preferences_notice_show(app, copied ?
            tr(app, "native.plugins.copied", "Code copied") :
            tr(app, "native.plugins.copyError", "Could not copy code"), !copied);
    }
}

static void plugin_settings(BongoCatApp *app, struct nk_context *context) {
    section_gap(context, 7);
    bongo_cat_pref_section(context, tr(app, "native.plugins.title", "Local plugins"));
    bool enabled = bongo_plugin_port(app) != 0;
    if (bongo_cat_pref_toggle(context, "plugin-enabled",
            tr(app, "native.plugins.enable", "Allow read-only access to model info"),
            tr(app, "native.plugins.session", "Off after restart"), &enabled)) {
        if (!bongo_plugin_enable(app, enabled))
            bongo_cat_preferences_notice_show(app, tr(app,
                "native.plugins.startError", "Could not start the local server"), true);
        bongo_cat_preferences_invalidate(app->preferences);
    }
    uint16_t port = bongo_plugin_port(app);
    if (!port) return;
    char endpoint[64];
    snprintf(endpoint, sizeof(endpoint), "ws://127.0.0.1:%u/plugin", (unsigned)port);
    nk_layout_row_dynamic(context, 28, 1);
    nk_label(context, endpoint, NK_TEXT_LEFT);
    plugin_slot(app, context, 0);
    plugin_slot(app, context, 1);
}

void bongo_cat_preferences_page_general(BongoCatApp *app, struct nk_context *context) {
    BongoCatAppOptions *options = &app->config.app;
    // Keep each option in its own native language so the list is recognizable
    // regardless of the language currently used by the settings window.
    const char *ui_languages[] = {"简体中文", "繁體中文", "English",
        "Français", "Deutsch", "日本語", "한국어", "Português",
        "Русский", "Español"};
    bongo_cat_pref_section(context, tr(app, "pages.preference.general.labels.appSettings",
        "Application Settings"));
    bool old_autostart = options->autostart;
    if (bongo_cat_pref_toggle(context, "autostart", tr(app,
        "pages.preference.general.labels.launchOnStartup", "Launch on Startup"), "",
        &options->autostart)) update_autostart(app, old_autostart);
    section_gap(context, 7);
    bongo_cat_pref_section(context, tr(app,
        "pages.preference.general.labels.appearanceSettings", "Appearance Settings"));
    section_gap(context, 6);
    const int language_to_ui[] = {2, 0, 1, 3, 4, 5, 6, 7, 8, 9};
    const BongoCatLanguage ui_to_language[] = {
        BONGO_CAT_LANG_ZH_CN, BONGO_CAT_LANG_ZH_TW,
        BONGO_CAT_LANG_EN_US, BONGO_CAT_LANG_FR_FR,
        BONGO_CAT_LANG_DE_DE, BONGO_CAT_LANG_JA_JP,
        BONGO_CAT_LANG_KO_KR, BONGO_CAT_LANG_PT_BR,
        BONGO_CAT_LANG_RU_RU, BONGO_CAT_LANG_ES_ES};
    int selected = bongo_cat_pref_combo(context,
        "language", tr(app, "pages.preference.general.labels.language",
        "Language"), "", ui_languages, BONGO_CAT_LANG_COUNT,
        language_to_ui[options->language]);
    options->language = ui_to_language[selected];
    const char *themes[] = {
        tr(app, "pages.preference.general.options.auto", "System"),
        tr(app, "pages.preference.general.options.lightMode", "Light"),
        tr(app, "pages.preference.general.options.darkMode", "Dark")};
    options->theme = (BongoCatTheme)bongo_cat_pref_theme(context,
        "theme", tr(app, "pages.preference.general.labels.themeMode",
        "Theme"), themes, options->theme);
    plugin_settings(app, context);
}
