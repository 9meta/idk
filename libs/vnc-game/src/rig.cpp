#include "vnc/game/rig.hpp"

#include <optional>

namespace vnc::game {

std::optional<float> RigReader::health_field(InstanceRef humanoid, bool max) const {
    const auto address = resolver_.field(humanoid, layout_.health);
    if (!address) return std::nullopt;
    const std::uint64_t delta = max ? layout_.max_health_delta : 0;
    if (!add_fits(*address, delta)) return std::nullopt;
    return read_at<float>(resolver_.reader(), *address + delta);
}

std::optional<RigSnapshot> RigReader::read(InstanceRef character) const {
    RigSnapshot snapshot;
    snapshot.character = character;

    if (layout_.require_humanoid) {
        const auto humanoid = resolver_.field(character, layout_.humanoid);
        if (!humanoid) return std::nullopt;
        const auto pointer = read_pointer(resolver_.reader(), *humanoid);
        if (!pointer || *pointer == 0) return std::nullopt;
        snapshot.humanoid = InstanceRef{*pointer};
    }

    if (snapshot.humanoid) {
        snapshot.health = health_field(snapshot.humanoid, false).value_or(0.0f);
        snapshot.max_health = health_field(snapshot.humanoid, true).value_or(0.0f);
    }

    const auto root = resolver_.child_by_name(character, layout_.root_name);
    if (!root) return std::nullopt;
    snapshot.root_part = *root;

    const auto root_primitive = resolver_.primitive(*root);
    if (!root_primitive) return std::nullopt;
    const auto origin = resolver_.position(*root_primitive);
    if (!origin) return std::nullopt;
    snapshot.origin = *origin;
    snapshot.head_position = *origin;

    if (const auto head = resolver_.child_by_name(character, layout_.head_name)) {
        snapshot.head = *head;
        if (const auto head_primitive = resolver_.primitive(*head)) {
            if (const auto head_position = resolver_.position(*head_primitive))
                snapshot.head_position = *head_position;
        }
    }

    return snapshot;
}

}
