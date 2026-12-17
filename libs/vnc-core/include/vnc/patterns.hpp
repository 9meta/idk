#pragma once

#include "vnc/pe.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace vnc {

struct Pattern {
    std::vector<std::uint8_t> bytes;
    std::vector<std::uint8_t> mask;
};

[[nodiscard]] std::optional<Pattern> CompilePattern(std::string_view signature);

[[nodiscard]] std::vector<std::uint64_t> FindPattern(const IReader& reader,
                                                     const Section& section,
                                                     const Pattern& pattern);

}
