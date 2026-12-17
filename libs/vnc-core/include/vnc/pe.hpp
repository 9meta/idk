#pragma once

#include "vnc/reader.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace vnc {

enum class Layout {

    Auto,

    Raw,

    Mapped,
};

struct Section {
    std::string name;

    std::uint64_t addr = 0;
    std::uint32_t rva = 0;
    std::uint32_t virtual_size = 0;
    std::uint32_t raw_size = 0;
    std::uint32_t characteristics = 0;

    [[nodiscard]] std::uint64_t Size() const noexcept {
        return virtual_size != 0 ? virtual_size : raw_size;
    }
};

struct PeInfo {
    std::uint16_t machine = 0;
    std::uint16_t section_count = 0;
    std::uint32_t timestamp = 0;
    std::uint32_t size_of_image = 0;
    std::uint32_t size_of_headers = 0;
    std::uint64_t nt_offset = 0;
    Layout layout = Layout::Raw;
    std::vector<Section> sections;

    [[nodiscard]] bool IsMapped() const noexcept { return layout == Layout::Mapped; }
};

[[nodiscard]] bool ReadPeInfo(const IReader& reader, PeInfo& out,
                              Layout layout = Layout::Auto, std::string* error = nullptr);

[[nodiscard]] std::vector<Section> Sections(const IReader& reader,
                                            Layout layout = Layout::Auto);

[[nodiscard]] bool ComputeFingerprint(const IReader& reader, std::string& hex,
                                      Layout layout = Layout::Auto);

[[nodiscard]] constexpr bool RangeFits(std::uint64_t offset, std::uint64_t length,
                                       std::uint64_t total) noexcept {
    return offset <= total && length <= total - offset;
}

inline void NormalizeSectionName(std::string_view name,
                                 std::array<std::uint8_t, 8>& out) noexcept {
    out.fill(0);
    const std::size_t take = std::min<std::size_t>(name.size(), out.size());
    std::copy_n(name.begin(), take, out.begin());
}

}
