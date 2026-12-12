#include "test.h"
#include "bongo_cat/app.h"
#include "bongo_cat/overlay.h"

#include <stdio.h>
#include <string.h>

typedef struct ParameterValue {
    char id[BONGO_CAT_ID_CAP];
    float value;
} ParameterValue;

static ParameterValue parameters[128];
static size_t parameter_count;
static bool left_hand, right_hand, left_trigger, right_trigger, left_thumb;
int bongo_cat_test_failures;

static float parameter(const char *id) {
    for (size_t i = parameter_count; i > 0; --i)
        if (strcmp(parameters[i - 1].id, id) == 0) return parameters[i - 1].value;
    return -999.0f;
}

bool bongo_cat_live2d_set_parameter(BongoCatLive2D *live2d, const char *id, float value) {
    (void)live2d;
    if (parameter_count >= sizeof(parameters) / sizeof(parameters[0])) return false;
    snprintf(parameters[parameter_count].id,
        sizeof(parameters[parameter_count].id), "%s", id);
    parameters[parameter_count++].value = value;
    return true;
}

bool bongo_cat_live2d_parameter(BongoCatLive2D *live2d, const char *id,
    BongoCatParameterRange *range) {
    (void)live2d; (void)id;
    if (!range) return false;
    *range = (BongoCatParameterRange){-1.0f, 1.0f, 0.0f};
    return true;
}

int bongo_cat_overlay_key(BongoCatOverlay *overlay, const char *name, bool pressed) {
    (void)overlay;
    if (strcmp(name, "KeyA") == 0 || strcmp(name, "DPadLeft") == 0)
        left_hand = pressed;
    else if (strcmp(name, "RightArrow") == 0 || strcmp(name, "South") == 0)
        right_hand = pressed;
    else if (strcmp(name, "LeftTrigger2") == 0) left_trigger = pressed;
    else if (strcmp(name, "RightTrigger2") == 0) right_trigger = pressed;
    else if (strcmp(name, "LeftThumb") == 0) left_thumb = pressed;
    return 0;
}

bool bongo_cat_overlay_hand_active(const BongoCatOverlay *overlay, bool right) {
    (void)overlay; return right ? right_hand : left_hand;
}

static BongoCatInputEvent input(BongoCatInputKind kind, const char *name, float value) {
    BongoCatInputEvent event = {.kind = kind, .value = value};
    snprintf(event.name, sizeof(event.name), "%s", name);
    return event;
}

static void test_model_inputs(BongoCatApp *app) {
    static const struct {
        const char *name;
        const char *parameter;
        bool mouse;
    } bindings[] = {
        {"KeyQ", "ParamKeyQ", false}, {"KeyW", "ParamKeyW", false},
        {"KeyE", "ParamKeyE", false}, {"KeyA", "ParamKeyA", false},
        {"KeyS", "ParamKeyS", false}, {"KeyD", "ParamKeyD", false},
        {"Space", "ParamKeySpace", false},
        {"ShiftLeft", "ParamKeyShift", false}, {"ShiftRight", "ParamKeyShift", false},
        {"ControlLeft", "ParamKeyCtrl", false}, {"ControlRight", "ParamKeyCtrl", false},
        {"Alt", "ParamKeyAlt", false}, {"AltGr", "ParamKeyAlt", false},
        {"Left", "ParamKeyMouseLeft", true}, {"Right", "ParamKeyMouseRight", true},
        {"Tab", "ParamKeyTab", false}, {"KeyR", "ParamKeyR", false},
        {"KeyF", "ParamKeyF", false},
    };
    for (size_t i = 0; i < sizeof(bindings) / sizeof(bindings[0]); ++i) {
        parameter_count = 0;
        BongoCatInputEvent event = input(bindings[i].mouse ? BONGO_CAT_INPUT_MOUSE_DOWN :
            BONGO_CAT_INPUT_KEY_DOWN, bindings[i].name, 1.0f);
        bongo_cat_app_apply_input(app, &event);
        CHECK(parameter(bindings[i].parameter) == 1.0f);
        event.kind = bindings[i].mouse ? BONGO_CAT_INPUT_MOUSE_UP : BONGO_CAT_INPUT_KEY_UP;
        bongo_cat_app_apply_input(app, &event);
        CHECK(parameter(bindings[i].parameter) == 0.0f);
    }

    parameter_count = 0;
    BongoCatInputEvent w = input(BONGO_CAT_INPUT_KEY_DOWN, "KeyW", 1.0f);
    BongoCatInputEvent q = input(BONGO_CAT_INPUT_KEY_DOWN, "KeyQ", 1.0f);
    bongo_cat_app_apply_input(app, &w);
    bongo_cat_app_apply_input(app, &q);
    w.kind = BONGO_CAT_INPUT_KEY_UP;
    bongo_cat_app_apply_auto_release(app, &w);
    CHECK(parameter("ParamKeyW") == 1.0f);
    parameter_count = 0;
    bongo_cat_app_sync_model_inputs(app);
    CHECK(parameter("ParamKeyW") == 1.0f);
    CHECK(parameter("ParamKeyQ") == 1.0f);
    bongo_cat_app_apply_input(app, &w);
    CHECK(parameter("ParamKeyW") == 0.0f);
    CHECK(parameter("ParamKeyQ") == 1.0f);
    q.kind = BONGO_CAT_INPUT_KEY_UP;
    bongo_cat_app_apply_input(app, &q);

    const char *left[] = {"ShiftLeft", "ControlLeft", "Alt"};
    const char *right[] = {"ShiftRight", "ControlRight", "AltGr"};
    const char *ids[] = {"ParamKeyShift", "ParamKeyCtrl", "ParamKeyAlt"};
    for (size_t i = 0; i < sizeof(left) / sizeof(left[0]); ++i) {
        parameter_count = 0;
        BongoCatInputEvent l = input(BONGO_CAT_INPUT_KEY_DOWN, left[i], 1.0f);
        BongoCatInputEvent r = input(BONGO_CAT_INPUT_KEY_DOWN, right[i], 1.0f);
        bongo_cat_app_apply_input(app, &l);
        bongo_cat_app_apply_input(app, &r);
        l.kind = BONGO_CAT_INPUT_KEY_UP;
        bongo_cat_app_apply_input(app, &l);
        CHECK(parameter(ids[i]) == 1.0f);
        r.kind = BONGO_CAT_INPUT_KEY_UP;
        bongo_cat_app_apply_input(app, &r);
        CHECK(parameter(ids[i]) == 0.0f);
    }
}

int main(void) {
    /* BongoCatApp contains the input queue and model catalogs and is too
       large for the default 1 MiB Windows test-thread stack. */
    static BongoCatApp app = {0};
    app.live2d = (BongoCatLive2D *)(uintptr_t)1;
    app.overlay = (BongoCatOverlay *)(uintptr_t)1;

    BongoCatInputEvent event = input(BONGO_CAT_INPUT_MOUSE_DOWN, "Middle", 1.0f);
    bongo_cat_app_apply_input(&app, &event);
    CHECK(parameter_count == 0);
    event = input(BONGO_CAT_INPUT_MOUSE_DOWN, "Left", 1.0f);
    bongo_cat_app_apply_input(&app, &event);
    CHECK(app.left_mouse_down);
    CHECK(parameter("ParamMouseLeftDown") == 1.0f);
    event = input(BONGO_CAT_INPUT_MOUSE_DOWN, "Right", 1.0f);
    bongo_cat_app_apply_input(&app, &event);
    CHECK(app.right_mouse_down);
    CHECK(parameter("ParamMouseRightDown") == 1.0f);
    event = input(BONGO_CAT_INPUT_MOUSE_UP, "Right", 0.0f);
    bongo_cat_app_apply_input(&app, &event);
    CHECK(!app.right_mouse_down && app.pointer_hit_dirty);
    CHECK(parameter("ParamMouseRightDown") == 0.0f);
    atomic_init(&app.input.raw_mouse_buttons, true);
    CHECK(bongo_cat_app_reconcile_mouse_buttons(&app, false, false));
    CHECK(app.left_mouse_down && parameter("ParamKeyMouseLeft") == 1.0f);
    CHECK(!bongo_cat_app_reconcile_mouse_buttons(&app, false, false));
    event = input(BONGO_CAT_INPUT_MOUSE_UP, "Left", 0.0f);
    bongo_cat_app_apply_input(&app, &event);
    CHECK(!app.left_mouse_down && parameter("ParamKeyMouseLeft") == 0.0f);
    atomic_store(&app.input.raw_mouse_buttons, false);

    event = input(BONGO_CAT_INPUT_KEY_DOWN, "KeyA", 1.0f);
    bongo_cat_app_apply_input(&app, &event);
    CHECK(parameter("CatParamLeftHandDown") == 1.0f);
    event = input(BONGO_CAT_INPUT_KEY_DOWN, "RightArrow", 1.0f);
    bongo_cat_app_apply_input(&app, &event);
    CHECK(parameter("CatParamRightHandDown") == 1.0f);
    event = input(BONGO_CAT_INPUT_KEY_UP, "KeyA", 0.0f);
    bongo_cat_app_apply_input(&app, &event);
    CHECK(parameter("CatParamLeftHandDown") == 0.0f);
    event = input(BONGO_CAT_INPUT_KEY_UP, "RightArrow", 0.0f);
    bongo_cat_app_apply_input(&app, &event);
    CHECK(parameter("CatParamRightHandDown") == 0.0f);

    event = input(BONGO_CAT_INPUT_GAMEPAD_AXIS, "LeftStickX", 0.5f);
    bongo_cat_app_apply_input(&app, &event);
    CHECK(parameter("CatParamStickLX") == 0.5f);
    CHECK(parameter("CatParamStickShowLeftHand") == 1.0f);
    CHECK(parameter("CatParamLeftHandDown") == 1.0f);
    event = input(BONGO_CAT_INPUT_GAMEPAD_BUTTON, "LeftThumb", 1.0f);
    bongo_cat_app_apply_input(&app, &event);
    CHECK(parameter("CatParamStickLeftDown") == 1.0f);
    event = input(BONGO_CAT_INPUT_GAMEPAD_AXIS, "LeftStickY", -0.5f);
    bongo_cat_app_apply_input(&app, &event);
    CHECK(parameter("CatParamStickLY") == -0.5f);
    event = input(BONGO_CAT_INPUT_GAMEPAD_AXIS, "RightStickX", -0.75f);
    bongo_cat_app_apply_input(&app, &event);
    CHECK(parameter("CatParamStickRX") == -0.75f);
    event = input(BONGO_CAT_INPUT_GAMEPAD_AXIS, "RightStickY", 0.25f);
    bongo_cat_app_apply_input(&app, &event);
    CHECK(parameter("CatParamStickRY") == 0.25f);
    event = input(BONGO_CAT_INPUT_GAMEPAD_BUTTON, "South", 1.0f);
    bongo_cat_app_apply_input(&app, &event);
    CHECK(right_hand);
    event = input(BONGO_CAT_INPUT_GAMEPAD_AXIS, "LeftTrigger2", 1.0f);
    bongo_cat_app_apply_input(&app, &event);
    event = input(BONGO_CAT_INPUT_GAMEPAD_AXIS, "RightTrigger2", 1.0f);
    bongo_cat_app_apply_input(&app, &event);
    CHECK(left_trigger && right_trigger);
    event = input(BONGO_CAT_INPUT_GAMEPAD_BUTTON, "LeftThumb", 1.0f);
    bongo_cat_app_apply_input(&app, &event);
    CHECK(left_thumb);

    bongo_cat_app_reset_gamepad(&app);
    CHECK(parameter("CatParamStickLX") == 0.0f);
    CHECK(parameter("CatParamStickLeftDown") == 0.0f);
    CHECK(parameter("CatParamStickShowLeftHand") == 0.0f);
    CHECK(parameter("CatParamLeftHandDown") == 0.0f);
    CHECK(!right_hand && !left_trigger && !right_trigger && !left_thumb);
    test_model_inputs(&app);
    return bongo_cat_test_failures ? 1 : 0;
}
