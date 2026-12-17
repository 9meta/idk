#include "vnc/game/trigger.hpp"

#include <limits>

namespace vnc::game {

std::optional<std::size_t> pick_trigger_target(std::span<const AimCandidate> candidates,
                                               Point2 crosshair,
                                               const TriggerOptions& options) {
    std::optional<std::size_t> best;
    float best_distance = std::numeric_limits<float>::infinity();

    for (std::size_t index = 0; index < candidates.size(); ++index) {
        const AimCandidate& candidate = candidates[index];
        if (options.require_visible && !candidate.visible) continue;

        const float distance = candidate.screen.distance_to(crosshair);
        if (distance > options.radius) continue;
        if (distance < best_distance) {
            best_distance = distance;
            best = index;
        }
    }

    return best;
}

bool trigger_ready(const TriggerState& state, const TriggerOptions& options, double now) {
    return state.armed && now - state.last_fire >= options.cooldown;
}

void trigger_mark(TriggerState& state, double now) { state.last_fire = now; }

}
