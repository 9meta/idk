#pragma once

#include "vnc/game/resolver.hpp"
#include "vnc/game/rig.hpp"
#include "vnc/game/types.hpp"

#include <cstddef>
#include <optional>

namespace vnc::game {

struct SnapshotOptions {
    std::size_t max_players = 128;
    float max_distance = 512.0f;
    bool include_local = false;
};

class PlayerSnapshotter {
public:
    PlayerSnapshotter(const DataModelResolver& resolver, RigLayout layout = {})
        : resolver_(resolver), rig_(resolver, layout) {}

    [[nodiscard]] std::optional<InstanceRef> players_service(InstanceRef data_model) const;

    [[nodiscard]] PlayerList capture(InstanceRef players_service, InstanceRef local_player,
                                     const SnapshotOptions& options = {}) const;

private:
    const DataModelResolver& resolver_;
    RigReader rig_;
};

}
