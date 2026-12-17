#pragma once

#include "vnc/game/aim.hpp"
#include "vnc/game/types.hpp"

#include <cstddef>
#include <optional>
#include <span>

namespace vnc::game {

struct TriggerOptions {
    float radius = 6.0f;
    double cooldown = 0.08;
    bool require_visible = true;
};

struct TriggerState {
    double last_fire = 0.0;
    bool armed = true;
};

[[nodiscard]] std::optional<std::size_t> pick_trigger_target(
    std::span<const AimCandidate> candidates, Point2 crosshair,
    const TriggerOptions& options);

[[nodiscard]] bool trigger_ready(const TriggerState& state, const TriggerOptions& options,
                                 double now);

void trigger_mark(TriggerState& state, double now);

}
