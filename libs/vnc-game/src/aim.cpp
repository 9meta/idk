#include "vnc/game/aim.hpp"

#include <algorithm>
#include <limits>

namespace vnc::game {

std::optional<AimChoice> pick_aim_target(std::span<const AimCandidate> candidates,
                                         Point2 center, const AimOptions& options) {
    std::optional<AimChoice> best;
    float best_score = std::numeric_limits<float>::infinity();

    for (std::size_t index = 0; index < candidates.size(); ++index) {
        const AimCandidate& candidate = candidates[index];
        if (options.require_visible && !candidate.visible) continue;
        if (options.max_distance > 0.0f && candidate.distance > options.max_distance) continue;

        const float offset = candidate.screen.distance_to(center);
        if (options.fov_radius > 0.0f && offset > options.fov_radius) continue;

        const float score = candidate.visible ? offset : offset * options.visibility_penalty;
        if (score < best_score) {
            best_score = score;
            best = AimChoice{index, score};
        }
    }

    return best;
}

float smoothing_alpha(float delta_seconds, float smooth) {
    const float clamped = std::clamp(smooth, 0.0f, 0.99f);
    return std::clamp(delta_seconds * 30.0f * (1.0f - clamped) + 0.02f, 0.0f, 1.0f);
}

Vector3 step_towards(const Vector3& current, const Vector3& target, float alpha) {
    const float t = std::clamp(alpha, 0.0f, 1.0f);
    return {current.x + (target.x - current.x) * t,
            current.y + (target.y - current.y) * t,
            current.z + (target.z - current.z) * t};
}

}
