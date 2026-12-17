#include "vnc/game/resolver.hpp"

#include "vnc/sso_string.hpp"

#include <algorithm>
#include <deque>
#include <utility>
#include <vector>

namespace vnc::game {

DataModelResolver::DataModelResolver(const OffsetTable& offsets, const IReader& reader,
                                     std::uint64_t module_base, ResolverLimits limits)
    : offsets_(offsets), reader_(reader), module_base_(module_base), limits_(limits) {}

bool DataModelResolver::usable() const noexcept {
    return reader_.IsOpen() && module_base_ != 0 && limits_.max_children != 0;
}

std::optional<std::uint64_t> DataModelResolver::field(InstanceRef instance,
                                                      OffsetId id) const {
    if (!instance) return std::nullopt;
    const auto offset = offsets_.Get(id);
    if (!offset || !add_fits(instance.address, *offset)) return std::nullopt;
    return instance.address + *offset;
}

std::optional<InstanceRef> DataModelResolver::pointer_field(InstanceRef base,
                                                            OffsetId id) const {
    const auto address = field(base, id);
    if (!address) return std::nullopt;
    const auto pointer = read_pointer(reader_, *address);
    if (!pointer || *pointer == 0) return std::nullopt;
    return InstanceRef{*pointer};
}

std::optional<InstanceRef> DataModelResolver::fake_data_model() const {
    const auto offset = offsets_.Get(OffsetId::FakeDataModel);
    if (!offset || !add_fits(module_base_, *offset)) return std::nullopt;
    const auto pointer = read_pointer(reader_, module_base_ + *offset);
    if (!pointer || *pointer == 0) return std::nullopt;
    return InstanceRef{*pointer};
}

std::optional<InstanceRef> DataModelResolver::real_data_model() const {
    const auto fake = fake_data_model();
    if (!fake) return std::nullopt;
    return pointer_field(*fake, OffsetId::RealDataModel);
}

std::optional<InstanceRef> DataModelResolver::visual_engine() const {
    const auto real = real_data_model();
    if (!real) return std::nullopt;
    return pointer_field(*real, OffsetId::VisualEngine);
}

std::optional<InstanceRef> DataModelResolver::parent(InstanceRef instance) const {
    return pointer_field(instance, OffsetId::Parent);
}

std::optional<std::string> DataModelResolver::name(InstanceRef instance) const {
    const auto address = field(instance, OffsetId::Name);
    if (!address) return std::nullopt;
    auto value = ReadSsoString(reader_, *address);
    if (value) return value;
    return read_cstring(reader_, *address, limits_.max_name);
}

std::optional<std::string> DataModelResolver::class_name(InstanceRef instance) const {
    const auto descriptor = pointer_field(instance, OffsetId::ClassDescriptor);
    if (!descriptor) return std::nullopt;
    const auto address = field(*descriptor, OffsetId::Name);
    if (!address) return std::nullopt;
    auto value = ReadSsoString(reader_, *address);
    if (value) return value;
    return read_cstring(reader_, *address, limits_.max_name);
}

VectorRead DataModelResolver::children(InstanceRef instance) const {
    const auto container = field(instance, OffsetId::Children);
    if (!container) return {};
    return read_pointer_vector(reader_, *container, {}, limits_.max_children);
}

std::optional<InstanceRef> DataModelResolver::child_by_name(InstanceRef instance,
                                                            std::string_view wanted) const {
    const VectorRead list = children(instance);
    for (const auto child : list.values) {
        if (child == 0) continue;
        const auto child_name = name(InstanceRef{child});
        if (child_name && *child_name == wanted) return InstanceRef{child};
    }
    return std::nullopt;
}

std::optional<InstanceRef> DataModelResolver::child_by_class(InstanceRef instance,
                                                             std::string_view wanted) const {
    const VectorRead list = children(instance);
    for (const auto child : list.values) {
        if (child == 0) continue;
        const auto value = class_name(InstanceRef{child});
        if (value && *value == wanted) return InstanceRef{child};
    }
    return std::nullopt;
}

bool DataModelResolver::visit_breadth(InstanceRef root, std::string_view wanted,
                                      std::size_t max_depth, InstanceRef& found) const {
    struct Node {
        InstanceRef instance;
        std::size_t depth = 0;
    };

    std::deque<Node> queue;
    queue.push_back({root, 0});
    std::size_t visited = 0;

    while (!queue.empty() && visited < limits_.max_nodes) {
        const Node node = queue.front();
        queue.pop_front();
        ++visited;
        if (!node.instance) continue;

        const auto value = class_name(node.instance);
        if (value && *value == wanted) {
            found = node.instance;
            return true;
        }
        if (node.depth >= max_depth) continue;

        const VectorRead list = children(node.instance);
        for (const auto child : list.values) {
            if (child != 0) queue.push_back({InstanceRef{child}, node.depth + 1});
            if (visited + queue.size() >= limits_.max_nodes) break;
        }
    }
    return false;
}

std::optional<InstanceRef> DataModelResolver::descendant_by_class(
    InstanceRef instance, std::string_view wanted, std::size_t max_depth) const {
    InstanceRef found;
    if (!visit_breadth(instance, wanted, std::min(max_depth, limits_.max_depth), found))
        return std::nullopt;
    return found;
}

std::optional<InstanceRef> DataModelResolver::local_player(InstanceRef data_model) const {
    return pointer_field(data_model, OffsetId::LocalPlayer);
}

std::optional<InstanceRef> DataModelResolver::character(InstanceRef player) const {
    return pointer_field(player, OffsetId::Character);
}

std::optional<InstanceRef> DataModelResolver::primitive(InstanceRef character) const {
    return pointer_field(character, OffsetId::Primitive);
}

std::optional<Vector3> DataModelResolver::position(InstanceRef primitive) const {
    const auto address = field(primitive, OffsetId::Position);
    if (!address) return std::nullopt;
    return read_vector(reader_, *address);
}

}
