#include "bongo_cat/model.h"
#include "../runtime/model_import.h"

#include "activity_expression.h"
#include "bongo_cat/json.h"
#include "bongo_cat/path.h"
#include <stdlib.h>
#include <string.h>

struct BongoCatLive2D {
    int width, height;
    bool loaded;
    char names[BONGO_CAT_BEHAVIOR_CAP][BONGO_CAT_ID_CAP];
    bool supported[BONGO_CAT_BEHAVIOR_CAP];
    size_t count;
    int activity;
};

static yyjson_doc *read_asset(const char *root, const char *file) {
    char path[BONGO_CAT_PATH_CAP];
    if (!file || !bongo_cat_path_join(path, sizeof(path), root, file)) return NULL;
    return bongo_cat_json_read_file(path, 0, NULL);
}

static void load_activity(BongoCatLive2D *value, const char *root, const char *setting) {
    value->count = 0;
    value->activity = -1;
    yyjson_doc *doc = read_asset(root, setting);
    if (!doc) return;
    yyjson_val *refs = yyjson_obj_get(yyjson_doc_get_root(doc), "FileReferences");
    yyjson_val *expressions = yyjson_obj_get(refs, "Expressions");
    size_t i, count;
    yyjson_val *item;
    yyjson_arr_foreach(expressions, i, count, item) {
        if (value->count == BONGO_CAT_BEHAVIOR_CAP) { value->count = 0; break; }
        const char *name = yyjson_get_str(yyjson_obj_get(item, "Name"));
        if (!name || !*name || strlen(name) >= BONGO_CAT_ID_CAP) continue;
        size_t n = value->count++;
        memcpy(value->names[n], name, strlen(name) + 1);
        yyjson_doc *expr = read_asset(root, yyjson_get_str(yyjson_obj_get(item, "File")));
        value->supported[n] = expr && activity_face_only(yyjson_doc_get_root(expr));
        yyjson_doc_free(expr);
    }
    yyjson_doc_free(doc);
}

static int activity_index(const BongoCatLive2D *value, const char *name) {
    if (!value || !name || !*name) return -1;
    int result = -1;
    for (size_t i = 0; i < value->count; ++i) {
        if (strcmp(value->names[i], name)) continue;
        if (result >= 0 || !value->supported[i]) return -1;
        result = (int)i;
    }
    return result;
}

bool bongo_cat_live2d_activity_supported(const BongoCatLive2D *value, const char *name) {
    return activity_index(value, name) >= 0;
}

void bongo_cat_live2d_activity_expression(BongoCatLive2D *value, const char *name) {
    if (value) value->activity = activity_index(value, name);
}

BongoCatLive2D *bongo_cat_live2d_create(const char *asset_root, BongoCatError *error) {
    (void)asset_root;
    BongoCatLive2D *value = calloc(1, sizeof(*value));
    if (!value) bongo_cat_error_set(error, BONGO_CAT_ERROR_MEMORY, "Cannot allocate Live2D runtime");
    return value;
}

void bongo_cat_live2d_destroy(BongoCatLive2D *live2d) { free(live2d); }

BongoCatResult bongo_cat_live2d_load(BongoCatLive2D *live2d, const char *model_dir,
    const char *setting_file, bool preset,
    const BongoCatLive2DRenderOptions *render_options, BongoCatError *error) {
    (void)preset; (void)render_options;
    if (!live2d || !model_dir || !setting_file) return BONGO_CAT_ERROR_ARGUMENT;
    if (!bongo_cat_import_manifest_valid(model_dir, setting_file, error))
        return BONGO_CAT_ERROR_FORMAT;
    load_activity(live2d, model_dir, setting_file);
    live2d->loaded = true;
    return BONGO_CAT_OK;
}

bool bongo_cat_live2d_ready(const BongoCatLive2D *live2d) {
    return live2d && live2d->loaded;
}

void bongo_cat_live2d_resize(BongoCatLive2D *live2d, int width, int height) {
    if (!live2d) return;
    live2d->width = width;
    live2d->height = height;
}
void bongo_cat_live2d_reshape(BongoCatLive2D *live2d, int width, int height) {
    bongo_cat_live2d_resize(live2d, width, height);
}

bool bongo_cat_live2d_update(BongoCatLive2D *live2d, float delta_seconds) {
    (void)live2d; (void)delta_seconds; return false;
}
void bongo_cat_live2d_draw(BongoCatLive2D *live2d) { (void)live2d; }
void bongo_cat_live2d_set_mirror(BongoCatLive2D *live2d, bool mirror) {
    (void)live2d; (void)mirror;
}
void bongo_cat_live2d_set_render_options(BongoCatLive2D *live2d,
    const BongoCatLive2DRenderOptions *options) {
    (void)live2d; (void)options;
}
void bongo_cat_live2d_set_dragging(BongoCatLive2D *live2d, float x, float y) {
    (void)live2d; (void)x; (void)y;
}
void bongo_cat_live2d_prepare_viewer_audit(BongoCatLive2D *live2d) { (void)live2d; }
bool bongo_cat_live2d_set_parameter(BongoCatLive2D *live2d, const char *id, float value) {
    (void)live2d; (void)id; (void)value; return false;
}
bool bongo_cat_live2d_parameter(BongoCatLive2D *value, const char *id, BongoCatParameterRange *range) {
    (void)value; (void)id; (void)range; return false;
}
bool bongo_cat_live2d_start_motion(BongoCatLive2D *value, const char *group, int index) {
    (void)value; (void)group; (void)index; return false;
}
bool bongo_cat_live2d_set_expression(BongoCatLive2D *value, int index) {
    (void)value; (void)index; return false;
}
int bongo_cat_live2d_expression(const BongoCatLive2D *value) {
    (void)value; return -1;
}
bool bongo_cat_live2d_visual_state(const BongoCatLive2D *value,
    BongoCatLive2DVisualState *state) {
    (void)value; (void)state; return false;
}
