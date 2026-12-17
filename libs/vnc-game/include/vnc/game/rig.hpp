#pragma once

#include "vnc/game/resolver.hpp"
#include "vnc/game/types.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

namespace vnc::game {

struct RigLayout {
    OffsetId humanoid = OffsetId::Humanoid;
    OffsetId health = OffsetId::Health;
    std::uint64_t max_health_delta = 4;
    std::string_view root_name = "HumanoidRootPart";
    std::string_view head_name = "Head";
    bool require_humanoid = true;
};

class RigReader {
public:
    RigReader(const DataModelResolver& resolver, RigLayout layout = {})
        : resolver_(resolver), layout_(layout) {}

    [[nodiscard]] std::optional<RigSnapshot> read(InstanceRef character) const;

private:
    [[nodiscard]] std::optional<float> health_field(InstanceRef humanoid,
                                                    bool max) const;

    const DataModelResolver& resolver_;
    RigLayout layout_;
};

}
