#include "vnc/game/snapshot.hpp"

#include <algorithm>
#include <optional>

namespace vnc::game {

std::optional<InstanceRef> PlayerSnapshotter::players_service(InstanceRef data_model) const {
    return resolver_.descendant_by_class(data_model, "Players", 4);
}

PlayerList PlayerSnapshotter::capture(InstanceRef players_service, InstanceRef local_player,
                                      const SnapshotOptions& options) const {
    PlayerList players;
    if (!players_service) return players;

    Vector3 local_origin{};
    if (const auto character = resolver_.character(local_player)) {
        if (const auto rig = rig_.read(*character)) local_origin = rig->origin;
    }

    const VectorRead children = resolver_.children(players_service);
    players.reserve(std::min(children.values.size(), options.max_players));

    for (const auto child : children.values) {
        if (players.size() >= options.max_players) break;
        if (child == 0) continue;

        const InstanceRef player{child};
        const bool local = local_player && child == local_player.address;
        if (local && !options.include_local) continue;

        const auto class_value = resolver_.class_name(player);
        if (!class_value || *class_value != "Player") continue;

        PlayerSnapshot snapshot;
        snapshot.player = player;
        snapshot.local = local;
        snapshot.name = resolver_.name(player).value_or(std::string{});

        const auto character = resolver_.character(player);
        if (character) {
            if (const auto rig = rig_.read(*character)) snapshot.rig = *rig;
        }

        snapshot.distance = snapshot.rig.origin.distance_to(local_origin);
        if (options.max_distance > 0.0f && snapshot.distance > options.max_distance) continue;

        players.push_back(std::move(snapshot));
    }

    return players;
}

}
