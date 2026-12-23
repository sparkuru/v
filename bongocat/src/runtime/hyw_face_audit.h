#pragma once
#include "runtime.h"

// Interrupt each fade at 100 ms while reversing the gaze. Verify the
// expression survives the input and that neutral recovers after clearing it.
static bool face_stress(BongoCatApp *app) {
    const char *channels[] = {"ParamEyeLOpen", "ParamEyeROpen", "ParamEyeBallX",
        "ParamEyeBallY", "ParamMouthOpenY", "ParamCheek", "ParamBrowForm"};
    for (int round = 0; round < 4; ++round) {
        for (int i = 0; i < 13; ++i) {
            if (!bongo_cat_live2d_set_expression(app->live2d, i)) return false;
            bongo_cat_live2d_set_dragging(app->live2d,
                i % 2 ? -1.f : 1.f, i % 4 < 2 ? 1.f : -1.f);
            for (int frame = 0; frame < 6; ++frame) {
                bongo_cat_app_step_live2d(app, 1.f / 60.f);
                if (bongo_cat_live2d_expression(app->live2d) != i) return false;
                for (size_t j = 0; j < SDL_arraysize(channels); ++j) {
                    BongoCatParameterRange p;
                    if (!bongo_cat_live2d_parameter(app->live2d, channels[j], &p) ||
                        !(p.value >= p.minimum && p.value <= p.maximum)) return false;
                }
            }
        }
    }
    if (!bongo_cat_live2d_set_expression(app->live2d, -1)) return false;
    bongo_cat_live2d_set_dragging(app->live2d, 0, 0);
    for (int frame = 0; frame < 90; ++frame)
        bongo_cat_app_step_live2d(app, 1.f / 60.f);
    BongoCatParameterRange cheek;
    return bongo_cat_live2d_parameter(app->live2d, "ParamCheek", &cheek) && SDL_fabsf(cheek.value) < .01f;
}
