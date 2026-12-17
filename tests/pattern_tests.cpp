#include "check.hpp"
#include "fixtures.hpp"
#include "vnc/patterns.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace {

vnc::Section Whole(const vnc::FileReader& reader) {
    return vnc::Section{".all", 0, 0, static_cast<std::uint32_t>(reader.Size()), 0, 0};
}

}

int main() {
    const auto pattern = vnc::CompilePattern("DE AD ?? EF 11 22");
    CHECK(pattern.has_value());
    CHECK(pattern->bytes.size() == 6);
    CHECK((pattern->mask == std::vector<std::uint8_t>{1, 1, 0, 1, 1, 1}));
    CHECK(pattern->bytes[2] == 0);

    CHECK(vnc::CompilePattern("DEADBEEF1122").has_value());
    CHECK(vnc::CompilePattern("de\tad\n?? ef 11 22").has_value());
    CHECK(vnc::CompilePattern("?").has_value());
    CHECK(vnc::CompilePattern("??").has_value());

    CHECK(!vnc::CompilePattern("").has_value());
    CHECK(!vnc::CompilePattern("   ").has_value());
    CHECK(!vnc::CompilePattern("GG").has_value());
    CHECK(!vnc::CompilePattern("A").has_value());
    CHECK(!vnc::CompilePattern("ABC").has_value());
    CHECK(!vnc::CompilePattern("DE AD X").has_value());
    CHECK(vnc::CompilePattern("DE?AD").has_value());
    CHECK(vnc::CompilePattern("DE AD?").has_value());

    const auto reader = fixture::MakeMappedPe();
    const auto sections = vnc::Sections(reader);
    CHECK(sections.size() == 2);
    const auto matches = vnc::FindPattern(reader, sections[1], *pattern);
    CHECK(matches.size() == 1);
    CHECK(matches[0] == 0x2050);

    const auto no_wildcard = vnc::CompilePattern("DE AD BE BF 11 22");
    CHECK(no_wildcard.has_value());
    CHECK(vnc::FindPattern(reader, sections[1], *no_wildcard).empty());

    {
        std::vector<std::uint8_t> bytes(9000, 0x90);
        constexpr std::array<std::uint8_t, 6> signature{0xDE, 0xAD, 0xBE, 0xEF, 0x11, 0x22};
        fixture::PutBytes(bytes, 4094, signature.data(), signature.size());
        const vnc::FileReader boundary(std::move(bytes));
        const auto section = Whole(boundary);
        const auto across = vnc::FindPattern(boundary, section, *pattern);
        CHECK(across.size() == 1);
        CHECK(across[0] == 4094);
    }

    {
        std::vector<std::uint8_t> bytes(64, 0);
        constexpr std::array<std::uint8_t, 6> signature{0xDE, 0xAD, 0xBE, 0xEF, 0x11, 0x22};
        constexpr std::array<std::size_t, 3> positions{0, 10, 58};
        for (const auto at : positions) {
            fixture::PutBytes(bytes, at, signature.data(), signature.size());
        }
        const vnc::FileReader many(std::move(bytes));
        const auto section = Whole(many);
        const auto all = vnc::FindPattern(many, section, *pattern);
        CHECK((all == std::vector<std::uint64_t>{0, 10, 58}));
    }

    {
        const vnc::FileReader tiny(std::vector<std::uint8_t>{0xDE, 0xAD});
        const auto section = Whole(tiny);
        CHECK(vnc::FindPattern(tiny, section, *pattern).empty());

        const vnc::FileReader closed;
        const vnc::Section closed_section{".x", 0, 0, 0, 0, 0};
        CHECK(vnc::FindPattern(closed, closed_section, *pattern).empty());
    }

    {
        const vnc::Section invalid{".x", 0x1000, 0, 0x1000, 0, 0};
        CHECK(vnc::FindPattern(reader, invalid, *pattern).empty());
    }

    {
        std::vector<std::uint8_t> bytes(16, 0);
        bytes[15] = 0xDE;
        const vnc::FileReader last(std::move(bytes));
        const auto section = Whole(last);
        const auto single = vnc::CompilePattern("DE");
        CHECK(single.has_value());
        CHECK((vnc::FindPattern(last, section, *single) == std::vector<std::uint64_t>{15}));
    }

    {
        std::string max;
        max.reserve(0x10000 * 3);
        for (std::size_t i = 0; i < 0x10000; ++i) max += "DE ";
        CHECK(vnc::CompilePattern(max).has_value());
        max += "DE";
        CHECK(!vnc::CompilePattern(max).has_value());
    }

    return 0;
}
