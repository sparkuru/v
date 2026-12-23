#ifndef BONGO_CAT_ACTIVITY_EXPRESSION_H
#define BONGO_CAT_ACTIVITY_EXPRESSION_H

#include <yyjson.h>

/* Model expressions can drive keys and hands too. Grant activity control
 * only when every channel is a recognized facial parameter. */
static bool activity_face_only(yyjson_val *root) {
    static const char *const allowed[] = {
        "ParamMouthForm", "ParamMouthOpenY", "ParamMouthPout",
        "ParamEyeLOpen", "ParamEyeROpen", "ParamEyeLSmile", "ParamEyeRSmile",
        "ParamBrowLY", "ParamBrowRY", "ParamBrowLAngle", "ParamBrowRAngle",
        "ParamBrowLForm", "ParamBrowRForm", "ParamCheek",
        "ParamEyeSmile", "ParamLidTilt", "ParamTear", "ParamBrowForm",
        "ParamEyeBallForm"
    };
    yyjson_val *parameters = yyjson_obj_get(root, "Parameters");
    if (!yyjson_arr_size(parameters)) return false;
    yyjson_val *item;
    size_t i, count;
    yyjson_arr_foreach(parameters, i, count, item) {
        yyjson_val *id = yyjson_obj_get(item, "Id");
        bool matched = false;
        for (size_t j = 0; j < sizeof(allowed) / sizeof(*allowed); ++j)
            if (yyjson_equals_str(id, allowed[j])) { matched = true; break; }
        if (!matched) return false;
    }
    return true;
}
#endif
