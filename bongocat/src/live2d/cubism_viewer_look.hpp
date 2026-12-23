#ifndef BONGO_CAT_CUBISM_VIEWER_LOOK_HPP
#define BONGO_CAT_CUBISM_VIEWER_LOOK_HPP

#include <Motion/ICubismUpdater.hpp>
#include <string>

namespace bongo_cat {

class ViewerLookUpdater final : public Csm::ICubismUpdater {
public:
    explicit ViewerLookUpdater(Csm::CubismModel &model);
    void set_target(Csm::csmFloat32 x, Csm::csmFloat32 y);
    void OnLateUpdate(Csm::CubismModel *model,
        Csm::csmFloat32 delta_seconds) override;

    void set_expression(const std::string &name, bool scripted);
    void finish_face(Csm::CubismModel &model, float dt);
private:
    bool portrait_ = false, scripted_ = false;
    std::string mood_;
    float age_ = 0, clock_ = 0, eye_x_ = 0, eye_y_ = 0, body_ = 0, roll_ = 0;
    float speech_time_ = 0;
    float sleeping_ = 0, speaking_ = 0, stillness_ = 0;
    struct Channel { int id; float value, lag; };
    Channel channels_[16]{};
    int count_ = 0;
    void update_portrait(Csm::CubismModel &model, float dt);
    enum class Axis { X, Y };
    struct Parameter {
        Csm::csmInt32 index;
        Axis axis;
        Csm::csmFloat32 weight;
    };

    void add_parameter(Csm::CubismModel &model, const char *id, Axis axis);
    void update_target(Csm::csmFloat32 delta_seconds);
    Csm::csmFloat32 x() const;
    Csm::csmFloat32 y() const;

    Parameter parameters_[5]{};
    Csm::csmInt32 parameter_count_ = 0;
    Csm::csmFloat32 target_x_ = 0.0f;
    Csm::csmFloat32 target_y_ = 0.0f;
    Csm::csmFloat32 face_x_ = 0.0f;
    Csm::csmFloat32 face_y_ = 0.0f;
    Csm::csmFloat32 velocity_x_ = 0.0f;
    Csm::csmFloat32 velocity_y_ = 0.0f;
    bool initialized_ = false;
};

} // namespace bongo_cat

#endif
