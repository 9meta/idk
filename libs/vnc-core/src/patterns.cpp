#include "vnc/patterns.hpp"

#include <algorithm>
#include <cctype>

namespace vnc {
namespace {

int HexValue(char value) {
    const auto ch = static_cast<unsigned char>(value);
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

bool IsSpace(char value) {
    return std::isspace(static_cast<unsigned char>(value)) != 0;
}

}

std::optional<Pattern> CompilePattern(std::string_view signature) {
    constexpr std::size_t kMaxPatternBytes = 0x10000;

    Pattern pattern;
    std::size_t cursor = 0;
    while (cursor < signature.size()) {
        while (cursor < signature.size() && IsSpace(signature[cursor])) ++cursor;
        if (cursor == signature.size()) break;

        if (pattern.bytes.size() >= kMaxPatternBytes) return std::nullopt;
        if (signature[cursor] == '?') {

            ++cursor;
            if (cursor < signature.size() && signature[cursor] == '?') ++cursor;
            pattern.bytes.push_back(0);
            pattern.mask.push_back(0);
            continue;
        }

        if (cursor + 1 >= signature.size()) return std::nullopt;
        const int high = HexValue(signature[cursor]);
        const int low = HexValue(signature[cursor + 1]);
        if (high < 0 || low < 0) return std::nullopt;
        pattern.bytes.push_back(static_cast<std::uint8_t>((high << 4) | low));
        pattern.mask.push_back(1);
        cursor += 2;
    }

    if (pattern.bytes.empty() || pattern.bytes.size() != pattern.mask.size()) return std::nullopt;
    return pattern;
}

std::vector<std::uint64_t> FindPattern(const IReader& reader, const Section& section,
                                       const Pattern& pattern) {
    std::vector<std::uint64_t> matches;
    if (!reader.IsOpen() || pattern.bytes.empty() ||
        pattern.bytes.size() != pattern.mask.size() || section.addr > reader.Size() ||
        section.Size() > reader.Size() - section.addr ||
        section.Size() < pattern.bytes.size())
        return matches;

    constexpr std::size_t kChunk = 0x1000;
    const std::size_t overlap = pattern.bytes.size() - 1;
    std::vector<std::uint8_t> buffer(kChunk + overlap);

    std::uint64_t consumed = 0;
    while (consumed < section.Size()) {
        const std::size_t amount =
            static_cast<std::size_t>(std::min<std::uint64_t>(kChunk, section.Size() - consumed));
        if (!reader.Read(section.addr + consumed, buffer.data(), amount)) return {};

        const std::uint64_t tail = consumed + amount < section.Size()
            ? std::min<std::uint64_t>(overlap, section.Size() - (consumed + amount))
            : 0;
        if (tail != 0 &&
            !reader.Read(section.addr + consumed + amount, buffer.data() + amount,
                         static_cast<std::size_t>(tail)))
            return {};

        const std::size_t scan_length = amount + static_cast<std::size_t>(tail);
        if (scan_length >= pattern.bytes.size()) {
            for (std::size_t index = 0; index + pattern.bytes.size() <= scan_length; ++index) {
                bool equal = true;
                for (std::size_t p = 0; p < pattern.bytes.size(); ++p) {
                    if (pattern.mask[p] != 0 && buffer[index + p] != pattern.bytes[p]) {
                        equal = false;
                        break;
                    }
                }
                const auto absolute = consumed + index;

                if (equal && absolute + pattern.bytes.size() > consumed)
                    matches.push_back(section.addr + absolute);
            }
        }
        consumed += amount;
    }

    matches.erase(std::unique(matches.begin(), matches.end()), matches.end());
    return matches;
}

}
