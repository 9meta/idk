#pragma once

#include "vnc/reader.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace vnc {

[[nodiscard]] std::optional<std::string> ReadSsoString(const IReader& reader,
                                                       std::uint64_t object_offset);

}
