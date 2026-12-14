#pragma once
#include "RE/Fallout.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace Aozora::PA::Core {
// Camera geometry adapted from the project's SimpleAimAssist target lock.
inline constexpr float kPreviewRange = 700.0f;

struct PreviewCamera {
    RE::NiPoint3 position, forward;
    RE::CameraState state;
};

inline bool ReadPreviewCamera(PreviewCamera& view) {
    auto* camera = RE::PlayerCamera::GetSingleton();
    if (!camera || !camera->currentState || !camera->GetCameraPosition(view.position, true)) return false;
    view.state = camera->currentState->id.get();
    if (view.state != RE::CameraState::kFirstPerson && view.state != RE::CameraState::k3rdPerson) return false;
    RE::NiQuaternion q{};
    camera->currentState->GetRotation(q);
    view.forward = {
        2.0f * (q.x * q.y - q.w * q.z),
        1.0f - 2.0f * (q.x * q.x + q.z * q.z),
        2.0f * (q.y * q.z + q.w * q.x)
    };
    return view.forward.Unitize() > 0.001f;
}

inline RE::NiPoint3 PreviewPoint(RE::TESObjectREFR& frame) {
    return frame.Get3D()->worldBound.center;
}

inline RE::NiPoint3 PreviewChestPoint(RE::TESObjectREFR& frame) {
    // Power armor furniture uses a ground-level origin; +125 aligns with the
    // upper-chest reactor point marked in the user's visual reference.
    auto point = frame.GetPosition();
    point.z += 125.0f;
    return point;
}

inline float PreviewAngle(const PreviewCamera& view, const RE::NiPoint3& point) {
    auto direction = point - view.position;
    if (direction.Unitize() <= 1.0f) return 180.0f;
    return std::acos(std::clamp(view.forward.Dot(direction), -1.0f, 1.0f)) *
        (180.0f / std::numbers::pi_v<float>);
}

inline bool ProjectPreviewPoint(const RE::NiPoint3& point, float& x, float& y) {
    const auto screen = RE::HUDMenuUtils::WorldPtToScreenPt3(point);
    x = screen.x;
    y = 1.0f - screen.y;
    return std::isfinite(x) && std::isfinite(y) && std::isfinite(screen.z) &&
        screen.z >= 0.0f && x >= 0.0f && x <= 1.0f && y >= 0.0f && y <= 1.0f;
}

inline bool PreviewLineOfSight(RE::TESObjectCELL& cell, const RE::NiPoint3& from,
    const RE::NiPoint3& point, RE::NiAVObject* frameRoot, RE::NiAVObject* playerRoot) {
    RE::bhkPickData ray;
    ray.SetStartEnd(from, point);
    auto* hit = cell.Pick(ray);
    if (ray.pickFailed) return false;
    if (!ray.HasHit()) return true;
    for (auto* node = hit; node; node = node->parent) {
        if (node == frameRoot || node == playerRoot) return true;
    }
    return false;
}

inline void StepPreviewAim(RE::PlayerCharacter& player, const PreviewCamera& view,
    const RE::NiPoint3& point, float delta) {
    const auto direction = point - view.position;
    const float targetYaw = std::atan2(direction.x, direction.y);
    const float targetPitch = -std::atan2(direction.z, std::hypot(direction.x, direction.y));
    constexpr float turn = 2.0f * std::numbers::pi_v<float>;
    const float blend = 1.0f - std::exp(-14.0f * delta);
    const float maxStep = 1.6f * delta;
    auto angle = player.data.angle;
    angle.z += std::clamp(std::remainder(targetYaw - angle.z, turn) * blend, -maxStep, maxStep);
    angle.x = std::clamp(angle.x + std::clamp((targetPitch - angle.x) * blend, -maxStep, maxStep), -1.45f, 1.45f);
    player.SetAngleOnReference(angle);
}
}
