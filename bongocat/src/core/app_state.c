#include "bongo_cat/app.h"
#include "bongo_cat/overlay.h"

#include <math.h>
#include <string.h>

typedef struct ModelInputBinding {
    const char *name;
    const char *parameter;
    uint32_t bit;
    bool mouse;
} ModelInputBinding;

static const ModelInputBinding model_inputs[] = {
    {"KeyQ", "ParamKeyQ", 1u << 0, false},
    {"KeyW", "ParamKeyW", 1u << 1, false},
    {"KeyE", "ParamKeyE", 1u << 2, false},
    {"KeyA", "ParamKeyA", 1u << 3, false},
    {"KeyS", "ParamKeyS", 1u << 4, false},
    {"KeyD", "ParamKeyD", 1u << 5, false},
    {"Space", "ParamKeySpace", 1u << 6, false},
    {"ShiftLeft", "ParamKeyShift", 1u << 7, false},
    {"ShiftRight", "ParamKeyShift", 1u << 8, false},
    {"ControlLeft", "ParamKeyCtrl", 1u << 9, false},
    {"ControlRight", "ParamKeyCtrl", 1u << 10, false},
    {"Alt", "ParamKeyAlt", 1u << 11, false},
    {"AltGr", "ParamKeyAlt", 1u << 12, false},
    {"Left", "ParamKeyMouseLeft", 1u << 13, true},
    {"Right", "ParamKeyMouseRight", 1u << 14, true},
    {"Tab", "ParamKeyTab", 1u << 15, false},
    {"KeyR", "ParamKeyR", 1u << 16, false},
    {"KeyF", "ParamKeyF", 1u << 17, false},
};

static void sync_model_parameter(BongoCatApp *app, const char *parameter) {
    uint32_t mask = 0;
    for (size_t i = 0; i < sizeof(model_inputs) / sizeof(model_inputs[0]); ++i)
        if (strcmp(model_inputs[i].parameter, parameter) == 0)
            mask |= model_inputs[i].bit;
    if (bongo_cat_live2d_set_parameter(app->live2d, parameter,
        (app->model_input_held & mask) ? 1.0f : 0.0f)) app->dirty = true;
}

void bongo_cat_app_sync_model_inputs(BongoCatApp *app) {
    if (!app || !app->live2d) return;
    for (size_t i = 0; i < sizeof(model_inputs) / sizeof(model_inputs[0]); ++i)
        sync_model_parameter(app, model_inputs[i].parameter);
}

static void track_model_input(BongoCatApp *app, const BongoCatInputEvent *event) {
    bool mouse = event->kind == BONGO_CAT_INPUT_MOUSE_DOWN ||
        event->kind == BONGO_CAT_INPUT_MOUSE_UP;
    bool keyboard = event->kind == BONGO_CAT_INPUT_KEY_DOWN ||
        event->kind == BONGO_CAT_INPUT_KEY_UP;
    if (!mouse && !keyboard) return;
    bool down = event->kind == BONGO_CAT_INPUT_KEY_DOWN ||
        event->kind == BONGO_CAT_INPUT_MOUSE_DOWN;
    for (size_t i = 0; i < sizeof(model_inputs) / sizeof(model_inputs[0]); ++i) {
        const ModelInputBinding *binding = &model_inputs[i];
        if (binding->mouse != mouse || strcmp(binding->name, event->name) != 0) continue;
        if (down) app->model_input_held |= binding->bit;
        else app->model_input_held &= ~binding->bit;
        sync_model_parameter(app, binding->parameter);
        break;
    }
}

static bool stick_active(float x, float y, bool pressed) {
    return pressed || fabsf(x) > 0.001f || fabsf(y) > 0.001f;
}

static void update_hands(BongoCatApp *app) {
    bool left_stick = stick_active(app->left_stick_x,
        app->left_stick_y, app->left_stick_pressed);
    bool right_stick = stick_active(app->right_stick_x,
        app->right_stick_y, app->right_stick_pressed);
    bongo_cat_live2d_set_parameter(app->live2d, "CatParamStickShowLeftHand", left_stick);
    bongo_cat_live2d_set_parameter(app->live2d, "CatParamStickShowRightHand", right_stick);
    bongo_cat_live2d_set_parameter(app->live2d, "CatParamLeftHandDown",
        (left_stick || bongo_cat_overlay_hand_active(app->overlay, false)) ? 1.0f : 0.0f);
    bongo_cat_live2d_set_parameter(app->live2d, "CatParamRightHandDown",
        (right_stick || bongo_cat_overlay_hand_active(app->overlay, true)) ? 1.0f : 0.0f);
}

static void apply_key(BongoCatApp *app, const char *name, bool pressed) {
    if (bongo_cat_overlay_key(app->overlay, name, pressed) < 0) return;
    update_hands(app);
    app->dirty = true;
}

static void set_axis(BongoCatApp *app, const char *id, float input) {
    BongoCatParameterRange range;
    if (!bongo_cat_live2d_parameter(app->live2d, id, &range)) return;
    float value = input * range.maximum;
    if (value < range.minimum) value = range.minimum;
    if (value > range.maximum) value = range.maximum;
    bongo_cat_live2d_set_parameter(app->live2d, id, value);
}

static void apply_gamepad(BongoCatApp *app, const BongoCatInputEvent *event) {
    const char *id = NULL;
    if (strcmp(event->name, "LeftStickX") == 0) {
        id = "CatParamStickLX"; app->left_stick_x = event->value;
    } else if (strcmp(event->name, "LeftStickY") == 0) {
        id = "CatParamStickLY"; app->left_stick_y = event->value;
    } else if (strcmp(event->name, "RightStickX") == 0) {
        id = "CatParamStickRX"; app->right_stick_x = event->value;
    } else if (strcmp(event->name, "RightStickY") == 0) {
        id = "CatParamStickRY"; app->right_stick_y = event->value;
    } else if (strcmp(event->name, "LeftThumb") == 0) {
        app->left_stick_pressed = event->value > 0.0f;
        apply_key(app, event->name, app->left_stick_pressed);
        bongo_cat_live2d_set_parameter(app->live2d, "CatParamStickLeftDown",
            app->left_stick_pressed);
    } else if (strcmp(event->name, "RightThumb") == 0) {
        app->right_stick_pressed = event->value > 0.0f;
        apply_key(app, event->name, app->right_stick_pressed);
        bongo_cat_live2d_set_parameter(app->live2d, "CatParamStickRightDown",
            app->right_stick_pressed);
    } else apply_key(app, event->name, event->value > 0.05f);
    if (id) set_axis(app, id, event->value);
    update_hands(app);
    app->dirty = true;
}

void bongo_cat_app_reset_gamepad(BongoCatApp *app) {
    if (!app || !app->live2d) return;
    app->left_stick_x = app->left_stick_y = 0.0f;
    app->right_stick_x = app->right_stick_y = 0.0f;
    app->left_stick_pressed = app->right_stick_pressed = false;
    const char *parameters[] = {"CatParamStickLX", "CatParamStickLY",
        "CatParamStickRX", "CatParamStickRY", "CatParamStickLeftDown",
        "CatParamStickRightDown"};
    for (size_t i = 0; i < sizeof(parameters) / sizeof(parameters[0]); ++i)
        bongo_cat_live2d_set_parameter(app->live2d, parameters[i], 0.0f);
    const char *buttons[] = {"South", "East", "West", "North", "Select", "Mode",
        "Start", "LeftTrigger", "RightTrigger", "LeftTrigger2", "RightTrigger2",
        "DPadUp", "DPadDown", "DPadLeft", "DPadRight", "Misc1", "Misc2",
        "Misc3", "Misc4", "Misc5", "Misc6", "RightPaddle1", "LeftPaddle1",
        "RightPaddle2", "LeftPaddle2", "Touchpad", "LeftThumb", "RightThumb"};
    for (size_t i = 0; i < sizeof(buttons) / sizeof(buttons[0]); ++i)
        apply_key(app, buttons[i], false);
    update_hands(app);
    app->dirty = true;
}

static void apply_input(BongoCatApp *app, const BongoCatInputEvent *event,
    bool track_model) {
    if (!app || !event || !app->live2d) return;
    if (track_model) track_model_input(app, event);
    switch (event->kind) {
    case BONGO_CAT_INPUT_KEY_DOWN: apply_key(app, event->name, true); break;
    case BONGO_CAT_INPUT_KEY_UP: apply_key(app, event->name, false); break;
    case BONGO_CAT_INPUT_MOUSE_DOWN:
    case BONGO_CAT_INPUT_MOUSE_UP: {
        if (strcmp(event->name, "Left") != 0 && strcmp(event->name, "Right") != 0)
            break;
        bool down = event->kind == BONGO_CAT_INPUT_MOUSE_DOWN;
        if (strcmp(event->name, "Left") == 0) app->left_mouse_down = down;
        else app->right_mouse_down = down;
        app->mouse_buttons_dirty = true;
        if (!down) app->pointer_hit_dirty = true;
        const char *id = strcmp(event->name, "Left") == 0
            ? "ParamMouseLeftDown" : "ParamMouseRightDown";
        bongo_cat_live2d_set_parameter(app->live2d, id, down ? 1.0f : 0.0f);
        app->dirty = true;
        break;
    }
    case BONGO_CAT_INPUT_GAMEPAD_BUTTON:
    case BONGO_CAT_INPUT_GAMEPAD_AXIS: apply_gamepad(app, event); break;
    default: break;
    }
}

void bongo_cat_app_apply_input(BongoCatApp *app, const BongoCatInputEvent *event) {
    apply_input(app, event, true);
}

void bongo_cat_app_apply_auto_release(BongoCatApp *app, const BongoCatInputEvent *event) {
    apply_input(app, event, false);
}

static bool reconcile_mouse_button(BongoCatApp *app, bool *current, bool pressed,
    const char *parameter) {
    if (*current == pressed) return false;
    *current = pressed;
    bongo_cat_live2d_set_parameter(app->live2d, parameter, pressed ? 1.0f : 0.0f);
    if (!pressed) {
        app->pointer_hit_dirty = true;
        app->pointer_hit_deadline_ns = 0;
    }
    app->dirty = true;
    return true;
}

bool bongo_cat_app_reconcile_mouse_buttons(BongoCatApp *app, bool left, bool right) {
    if (!app) return false;
    bool changed = app->mouse_buttons_dirty;
    app->mouse_buttons_dirty = false;
    if (atomic_load_explicit(&app->input.raw_mouse_buttons, memory_order_acquire))
        return changed;
    changed = reconcile_mouse_button(app, &app->left_mouse_down, left,
        "ParamMouseLeftDown") || changed;
    changed = reconcile_mouse_button(app, &app->right_mouse_down, right,
        "ParamMouseRightDown") || changed;
    return changed;
}
