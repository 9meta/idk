#pragma once

#include "vnc/game/types.hpp"
#include "vnc/reader.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string_view>
#include <type_traits>
#include <vector>

namespace vnc::game {

[[nodiscard]] inline bool add_fits(std::uint64_t address, std::uint64_t amount) noexcept {
    return address <= UINT64_MAX - amount;
}

template <class T>
[[nodiscard]] std::optional<T> read_at(const IReader& reader, std::uint64_t address) {
    static_assert(std::is_trivially_copyable_v<T>);
    if (!add_fits(address, sizeof(T))) return std::nullopt;
    T value{};
    if (!reader.Read(address, &value, sizeof(T))) return std::nullopt;
    return value;
}

[[nodiscard]] inline std::optional<std::uint64_t> read_pointer(const IReader& reader,
                                                               std::uint64_t address) {
    return read_at<std::uint64_t>(reader, address);
}

[[nodiscard]] inline std::optional<Vector3> read_vector(const IReader& reader,
                                                        std::uint64_t address) {
    return read_at<Vector3>(reader, address);
}

[[nodiscard]] inline std::optional<std::array<float, 3>> read_floats(const IReader& reader,
                                                                     std::uint64_t address) {
    return read_at<std::array<float, 3>>(reader, address);
}

[[nodiscard]] inline std::optional<std::string> read_cstring(const IReader& reader,
                                                             std::uint64_t address,
                                                             std::size_t limit = 256) {
    std::string out;
    out.reserve(limit);
    for (std::size_t index = 0; index < limit; ++index) {
        const auto ch = read_at<char>(reader, address + index);
        if (!ch || *ch == '\0') break;
        out.push_back(*ch);
    }
    return out;
}

struct VectorLayout {
    std::uint64_t begin = 0x8;
    std::uint64_t end = 0x10;
    std::uint64_t element_size = sizeof(std::uint64_t);
};

struct VectorRead {
    std::vector<std::uint64_t> values;
    bool truncated = false;
};

[[nodiscard]] inline VectorRead read_pointer_vector(const IReader& reader,
                                                    std::uint64_t container,
                                                    const VectorLayout& layout,
                                                    std::size_t limit) {
    VectorRead result;
    if (container == 0 || limit == 0) return result;

    const auto begin = read_pointer(reader, container + layout.begin);
    const auto end = read_pointer(reader, container + layout.end);
    if (!begin || !end || *end <= *begin || layout.element_size == 0) return result;

    const std::uint64_t span = *end - *begin;
    std::uint64_t count = span / layout.element_size;
    if (count > limit) {
        count = limit;
        result.truncated = true;
    }

    result.values.reserve(static_cast<std::size_t>(count));
    for (std::uint64_t index = 0; index < count; ++index) {
        const auto value = read_pointer(reader, *begin + index * layout.element_size);
        if (!value) break;
        result.values.push_back(*value);
    }
    return result;
}

}
