#include "vnc/sso_string.hpp"

#include <limits>

namespace vnc {
namespace {

bool AddFits(std::uint64_t value, std::uint64_t amount) {
    return value <= std::numeric_limits<std::uint64_t>::max() - amount;
}

}

std::optional<std::string> ReadSsoString(const IReader& reader, std::uint64_t object_offset) {
    if (!reader.IsOpen() || !AddFits(object_offset, 24)) return std::nullopt;

    std::uint64_t length = 0;
    std::uint64_t capacity = 0;
    if (!reader.Read(object_offset + 16, length) || !reader.Read(object_offset + 24, capacity) ||
        length == 0 || length > 4096 || capacity < length || capacity > 1024 * 1024) {
        return std::nullopt;
    }

    std::string value(static_cast<std::size_t>(length), '\0');
    if (capacity <= 15) {
        if (length > 15 || !reader.Read(object_offset, value.data(), value.size()))
            return std::nullopt;
    } else {
        std::uint64_t absolute_pointer = 0;
        if (!reader.Read(object_offset, absolute_pointer) ||
            absolute_pointer < reader.Base())
            return std::nullopt;
        const auto local_offset = absolute_pointer - reader.Base();
        if (!reader.Read(local_offset, value.data(), value.size())) return std::nullopt;
    }
    return value;
}

}
