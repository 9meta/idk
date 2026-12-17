#pragma once

#include "vnc/game/types.hpp"

#include <cstddef>
#include <optional>
#include <span>

namespace vnc::game {

struct AimOptions {
    float fov_radius = 0.0f;
    float max_distance = 0.0f;
    bool require_visible = false;
    float visibility_penalty = 2.0f;
};

struct AimCandidate {
    Point2 screen;
    float distance = 0.0f;
    bool visible = true;
};

struct AimChoice {
    std::size_t index = 0;
    float score = 0.0f;
};

[[nodiscard]] std::optional<AimChoice> pick_aim_target(std::span<const AimCandidate> candidates,
                                                       Point2 center,
                                                       const AimOptions& options);

[[nodiscard]] float smoothing_alpha(float delta_seconds, float smooth);

[[nodiscard]] Vector3 step_towards(const Vector3& current, const Vector3& target, float alpha);

}
