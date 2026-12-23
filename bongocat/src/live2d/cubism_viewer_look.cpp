#include "cubism_viewer_look.hpp"

#include <CubismFramework.hpp>
#include <Id/CubismIdManager.hpp>
#include <algorithm>
#include <cmath>

namespace bongo_cat {

namespace {
constexpr Csm::csmFloat32 frame_rate = 30.0f;
constexpr Csm::csmFloat32 maximum_speed = 7.2727275f / frame_rate;
constexpr Csm::csmFloat32 acceleration_time = 0.15f;
// Full-screen pointer mapping needs roughly pixel precision to avoid visible steps.
constexpr Csm::csmFloat32 epsilon = 0.001f;
constexpr Csm::csmFloat32 viewer_input_gain = 1.2f;
}

ViewerLookUpdater::ViewerLookUpdater(Csm::CubismModel &model)
    : Csm::ICubismUpdater(Csm::CubismUpdateOrder_Look) {
    add_parameter(model, "ParamAngleX", Axis::X);
    add_parameter(model, "ParamAngleY", Axis::Y);
    add_parameter(model, "ParamEyeBallX", Axis::X);
    add_parameter(model, "ParamEyeBallY", Axis::Y);
    add_parameter(model, "ParamBodyAngleX", Axis::X);
    auto index = [&](const char *id) {
        return model.GetParameterIndex(Csm::CubismFramework::GetIdManager()->GetId(id));
    };
    auto has = [&](const char *id) {
        const int i = index(id);
        return i >= 0 && i < model.GetParameterCount();
    };
    portrait_ = has("ParamLockNear") && has("ParamLidTilt") && has("ParamEyeSmile");
    if (!portrait_) return;
    auto bind = [&](const char *id, float lag) {
        if (has(id)) channels_[count_++] = {index(id), model.GetParameterDefaultValue(index(id)), lag};
    };
    bind("ParamEyeLOpen", .042f); bind("ParamEyeROpen", .042f);
    bind("ParamEyeSmile", .06f); bind("ParamLidTilt", .06f);
    bind("ParamBrowLY", .055f); bind("ParamBrowRY", .055f);
    bind("ParamBrowForm", .055f); bind("ParamEyeBallForm", .06f);
    bind("ParamCheek", .16f); bind("ParamTear", .13f);
    bind("ParamMouthOpenY", .07f); bind("ParamMouthForm", .09f);
    bind("ParamMouthPout", .08f);
}

void ViewerLookUpdater::add_parameter(Csm::CubismModel &model,
    const char *id, Axis axis) {
    if (parameter_count_ >= 5) return;
    Csm::CubismIdHandle handle =
        Csm::CubismFramework::GetIdManager()->GetId(id);
    Csm::csmInt32 index = model.GetParameterIndex(handle);
    if (index < 0 || index >= model.GetParameterCount()) return;
    parameters_[parameter_count_++] = {index, axis, 1.0f};
}

void ViewerLookUpdater::set_target(Csm::csmFloat32 x,
    Csm::csmFloat32 y) {
    target_x_ = std::max(-1.0f, std::min(1.0f, x));
    target_y_ = std::max(-1.0f, std::min(1.0f, y));
}

void ViewerLookUpdater::update_target(Csm::csmFloat32 delta_seconds) {
    if (!initialized_) {
        initialized_ = true;
        return;
    }
    const Csm::csmFloat32 delta_weight = delta_seconds * frame_rate;
    const Csm::csmFloat32 maximum_acceleration =
        delta_weight * maximum_speed / (acceleration_time * frame_rate);
    const Csm::csmFloat32 dx = target_x_ - face_x_;
    const Csm::csmFloat32 dy = target_y_ - face_y_;
    if (std::fabs(dx) <= epsilon && std::fabs(dy) <= epsilon) return;

    const Csm::csmFloat32 distance = std::sqrt(dx * dx + dy * dy);
    const Csm::csmFloat32 desired_x = maximum_speed * dx / distance;
    const Csm::csmFloat32 desired_y = maximum_speed * dy / distance;
    Csm::csmFloat32 acceleration_x = desired_x - velocity_x_;
    Csm::csmFloat32 acceleration_y = desired_y - velocity_y_;
    const Csm::csmFloat32 acceleration = std::sqrt(
        acceleration_x * acceleration_x + acceleration_y * acceleration_y);
    if (acceleration > maximum_acceleration) {
        acceleration_x *= maximum_acceleration / acceleration;
        acceleration_y *= maximum_acceleration / acceleration;
    }
    velocity_x_ += acceleration_x;
    velocity_y_ += acceleration_y;

    const Csm::csmFloat32 stopping_speed = 0.5f * (
        std::sqrt(maximum_acceleration * maximum_acceleration +
            8.0f * maximum_acceleration * distance) - maximum_acceleration);
    const Csm::csmFloat32 speed =
        std::sqrt(velocity_x_ * velocity_x_ + velocity_y_ * velocity_y_);
    if (speed > stopping_speed) {
        velocity_x_ *= stopping_speed / speed;
        velocity_y_ *= stopping_speed / speed;
    }
    face_x_ += velocity_x_;
    face_y_ += velocity_y_;
}

Csm::csmFloat32 ViewerLookUpdater::x() const {
    return std::fabs(face_x_) < epsilon ? 0.0f : face_x_;
}

Csm::csmFloat32 ViewerLookUpdater::y() const {
    return std::fabs(face_y_) < epsilon ? 0.0f : face_y_;
}

void ViewerLookUpdater::OnLateUpdate(Csm::CubismModel *model,
    Csm::csmFloat32 delta_seconds) {
    if (!model) return;
    if (portrait_ && !scripted_) { update_portrait(*model, delta_seconds); return; }
    update_target(delta_seconds);
    const Csm::csmFloat32 input_x = x();
    const Csm::csmFloat32 input_y = y();
    for (Csm::csmInt32 i = 0; i < parameter_count_; ++i) {
        const Parameter &parameter = parameters_[i];
        const Csm::csmFloat32 current =
            model->GetParameterValue(parameter.index);
        const Csm::csmFloat32 bound = current >= 0.0f
            ? model->GetParameterMaximumValue(parameter.index)
            : model->GetParameterMinimumValue(parameter.index);
        const Csm::csmFloat32 input =
            parameter.axis == Axis::X ? input_x : input_y;
        model->AddParameterValue(parameter.index,
            input * std::fabs(bound) * viewer_input_gain, parameter.weight);
    }
}

namespace {
float smooth(float value, float goal, float dt, float tau) {
    return goal + (value - goal) * std::exp(-dt / tau);
}
float ramp(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}
int parameter_id(Csm::CubismModel &model, const char *name) {
    return model.GetParameterIndex(Csm::CubismFramework::GetIdManager()->GetId(name));
}
}

void ViewerLookUpdater::set_expression(const std::string &name, bool scripted) {
    if (!portrait_) return;
    if (mood_ != name) {
        if (name == "Speak" && speaking_ < .001f) speech_time_ = 0;
        mood_ = name;
        age_ = 0;
    }
    scripted_ = scripted;
}

void ViewerLookUpdater::update_portrait(Csm::CubismModel &model, float dt) {
    clock_ += dt;
    age_ += dt;
    float gain = 1, head = 1, dx = 0, dy = 0, pitch = 0, tilt = 0;
    if (mood_ == "Smile") gain = .9f;
    if (mood_ == "Sad") { gain = .45f; dy = -.32f; pitch = -2; }
    if (mood_ == "Pout") { gain = .65f; dx = .23f; }
    if (mood_ == "Speak") gain = .9f;
    if (mood_ == "Focus") head = .38f;
    if (mood_ == "Surprised") pitch = 3 * ramp(age_ / .1f) * std::exp(-age_ * 3);
    if (mood_ == "Daydream") {
        gain = .15f;
        dx = .52f * std::sin(clock_ * .76f) + .10f * std::sin(clock_ * 1.17f);
        dy = .18f + .22f * std::cos(clock_ * 1.06f);
    }
    if (mood_ == "Sleep") { gain = 0; pitch = -4; tilt = -1; }
    if (mood_ == "Joy") { gain = .5f; pitch = .7f * std::sin(age_ * 5); }
    if (mood_ == "Wink") { gain = .8f; tilt = -2; }
    if (mood_ == "Curious") tilt = 5 * ramp((age_ - .12f) / .36f);
    if (mood_ == "Shy") {
        // Glance back briefly without dragging the head along with the eyes.
        const float phase = std::fmod(age_, 10.7f);
        const float glance = ramp((phase - 9.25f) / .22f) * ramp((9.88f - phase) / .28f);
        const float avoid = ramp((age_ - .15f) / .22f) * (1 - .76f * glance);
        gain = 1 - .70f * avoid;
        head = .30f / gain;
        dx = .64f * avoid;
        dy = -.66f * avoid;
        pitch = -3.6f * ramp((age_ - .35f) / .38f);
    }
    const float tau = mood_ == "Angry" ? .06f : mood_ == "Daydream" ? .25f :
        mood_ == "Focus" ? .10f : .082f;
    eye_x_ = smooth(eye_x_, target_x_ * gain + dx, dt, tau);
    eye_y_ = smooth(eye_y_, target_y_ * gain + dy, dt, tau);
    face_x_ = smooth(face_x_, target_x_ * gain * head, dt, .18f);
    face_y_ = smooth(face_y_, target_y_ * gain * head + pitch / 8, dt, .20f);
    body_ = smooth(body_, target_x_ * gain * head, dt, .32f);
    roll_ = smooth(roll_, tilt, dt, .20f);
    sleeping_ = smooth(sleeping_, mood_ == "Sleep" ? 1.f : 0.f, dt, .25f);
    stillness_ = smooth(stillness_, mood_ == "Focus" || mood_ == "Sleep" ? 1.f : 0.f, dt, .2f);
    auto pose = [&](const char *name, float target, float idle) {
        int id = parameter_id(model, name);
        model.SetParameterValue(id, target + model.GetParameterValue(id) * idle * (1 - stillness_));
    };
    pose("ParamAngleX", face_x_ * 8, .24f);
    pose("ParamAngleY", face_y_ * 8, .28f);
    pose("ParamAngleZ", roll_, .38f);
    pose("ParamBodyAngleX", body_ * 9, .3f);
    model.SetParameterValue(parameter_id(model, "ParamBreath"),
        .5f - .49f * std::cos(clock_ * 1.19f), sleeping_);
    // Constrain corner travel without flattening the iris or changing the eyelid.
    const float openness = std::clamp(std::max(
        model.GetParameterValue(parameter_id(model, "ParamEyeLOpen")),
        model.GetParameterValue(parameter_id(model, "ParamEyeROpen"))), 0.f, 1.f);
    float x = eye_x_ * (.80f - .13f * std::fabs(face_x_));
    float y = eye_y_ * (.36f + .23f * openness - .12f * std::fabs(x));
    pose("ParamEyeBallX", x, .11f);
    pose("ParamEyeBallY", y, .10f);
}

// The SDK has already combined expression and idle blink. Filter only the
// resulting face channels, so an interrupted fade starts at the displayed pose.
void ViewerLookUpdater::finish_face(Csm::CubismModel &model, float dt) {
    if (!portrait_ || scripted_) return;
    for (int i = 0; i < count_; i++) {
        Channel &c = channels_[i];
        float target = model.GetParameterValue(c.id);
        float lag = c.lag;
        if (i < 2 && target < c.value && age_ > .4f) lag = .012f;
        c.value = smooth(c.value, target, dt, lag);
        model.SetParameterValue(c.id, c.value);
    }
    speaking_ = smooth(speaking_, mood_ == "Speak" ? 1.f : 0.f, dt, .085f);
    if (speaking_ < .001f) return;
    struct Phone { float time, form, open; };
    static constexpr Phone phones[] = {
        {0,0,0}, {.12f,.52f,1}, {.18f,.56f,.93f}, {.28f,.65f,.32f}, {.36f,0,0},
        {.54f,-.75f,.43f}, {.68f,.5f,.68f}, {.8f,0,.91f}, {1.02f,0,0},
        {1.18f,0,0}, {1.35f,.5f,.64f}, {1.46f,.6f,.31f}, {1.62f,0,0},
        {1.74f,.46f,.98f}, {1.94f,-.6f,.38f}, {2.11f,0,0}, {2.34f,0,0}
    };
    speech_time_ += dt;
    float t = std::fmod(speech_time_ + .06f * std::sin(speech_time_ * 2.8f), 2.34f);
    for (size_t i = 1; i < sizeof(phones) / sizeof(*phones); ++i) {
        const auto &a = phones[i-1], &b = phones[i];
        if (t > b.time) continue;
        float mix = ramp((t - a.time) / (b.time - a.time));
        model.SetParameterValue(parameter_id(model, "ParamMouthForm"),
            a.form + (b.form - a.form) * mix, speaking_);
        model.SetParameterValue(parameter_id(model, "ParamMouthOpenY"),
            a.open + (b.open - a.open) * mix, speaking_);
        break;
    }
}

} // namespace bongo_cat
