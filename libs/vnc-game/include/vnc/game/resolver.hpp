#pragma once

#include "vnc/game/memory.hpp"
#include "vnc/game/types.hpp"
#include "vnc/offsets.hpp"
#include "vnc/reader.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace vnc::game {

struct ResolverLimits {
    std::size_t max_children = 4096;
    std::size_t max_nodes = 32768;
    std::size_t max_depth = 6;
    std::size_t max_name = 128;
};

class DataModelResolver {
public:
    DataModelResolver(const OffsetTable& offsets, const IReader& reader,
                      std::uint64_t module_base, ResolverLimits limits = {});

    [[nodiscard]] bool usable() const noexcept;
    [[nodiscard]] InstanceRef module() const noexcept { return {module_base_}; }
    [[nodiscard]] const ResolverLimits& limits() const noexcept { return limits_; }
    [[nodiscard]] const IReader& reader() const noexcept { return reader_; }
    [[nodiscard]] const OffsetTable& offsets() const noexcept { return offsets_; }

    [[nodiscard]] std::optional<InstanceRef> fake_data_model() const;
    [[nodiscard]] std::optional<InstanceRef> real_data_model() const;
    [[nodiscard]] std::optional<InstanceRef> visual_engine() const;

    [[nodiscard]] std::optional<std::uint64_t> field(InstanceRef instance,
                                                     OffsetId id) const;
    [[nodiscard]] std::optional<InstanceRef> parent(InstanceRef instance) const;

    [[nodiscard]] std::optional<std::string> name(InstanceRef instance) const;
    [[nodiscard]] std::optional<std::string> class_name(InstanceRef instance) const;

    [[nodiscard]] VectorRead children(InstanceRef instance) const;
    [[nodiscard]] std::optional<InstanceRef> child_by_name(InstanceRef instance,
                                                           std::string_view name) const;
    [[nodiscard]] std::optional<InstanceRef> child_by_class(InstanceRef instance,
                                                            std::string_view class_name) const;

    [[nodiscard]] std::optional<InstanceRef> descendant_by_class(
        InstanceRef instance, std::string_view class_name, std::size_t max_depth = 4) const;

    [[nodiscard]] std::optional<InstanceRef> local_player(InstanceRef data_model) const;
    [[nodiscard]] std::optional<InstanceRef> character(InstanceRef player) const;
    [[nodiscard]] std::optional<InstanceRef> primitive(InstanceRef character) const;
    [[nodiscard]] std::optional<Vector3> position(InstanceRef primitive) const;

private:
    [[nodiscard]] std::optional<InstanceRef> pointer_field(InstanceRef base, OffsetId id) const;
    [[nodiscard]] bool visit_breadth(InstanceRef root, std::string_view class_name,
                                     std::size_t max_depth, InstanceRef& found) const;

    const OffsetTable& offsets_;
    const IReader& reader_;
    std::uint64_t module_base_ = 0;
    ResolverLimits limits_;
};

}
