#include "check.hpp"
#include "fixtures.hpp"
#include "vnc/pe.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace {

vnc::FileReader FromBytes(std::vector<std::uint8_t> bytes) {
    return vnc::FileReader(std::move(bytes));
}

}

int main() {

    const auto mapped = fixture::MakeMappedPe();
    vnc::PeInfo info;
    std::string error;
    CHECK(vnc::ReadPeInfo(mapped, info, vnc::Layout::Auto, &error));
    CHECK(error.empty());
    CHECK(info.IsMapped());
    CHECK(info.machine == 0x8664);
    CHECK(info.sections.size() == 2);
    CHECK(info.sections[0].name == ".text");
    CHECK(info.sections[1].addr == 0x2000);
    CHECK(info.size_of_image == 0x3000);
    CHECK(info.size_of_headers == 0x400);

    const auto raw = fixture::MakeRawPe();
    CHECK(vnc::ReadPeInfo(raw, info, vnc::Layout::Auto, &error));
    CHECK(!info.IsMapped());
    CHECK(info.sections[1].addr == 0x600);

    CHECK(vnc::ReadPeInfo(mapped, info, vnc::Layout::Raw, &error));
    CHECK(!info.IsMapped());
    CHECK(info.sections[0].addr == 0x400);
    auto padded = raw.Bytes();
    padded.resize(0x3000);
    vnc::FileReader padded_reader(std::move(padded));
    CHECK(vnc::ReadPeInfo(padded_reader, info, vnc::Layout::Mapped, &error));
    CHECK(info.IsMapped());
    CHECK(info.sections[1].addr == 0x2000);

    CHECK(!vnc::ReadPeInfo(raw, info, vnc::Layout::Mapped, &error));
    CHECK(!error.empty());

    {
        auto bytes = mapped.Bytes();
        bytes[0] = 0;
        CHECK(!vnc::ReadPeInfo(FromBytes(bytes), info, vnc::Layout::Auto, &error));
    }
    {
        auto bytes = mapped.Bytes();
        fixture::Put<std::uint32_t>(bytes, 0x3C, 0);
        CHECK(!vnc::ReadPeInfo(FromBytes(bytes), info, vnc::Layout::Auto, &error));
    }
    {
        auto bytes = mapped.Bytes();
        fixture::Put<std::uint32_t>(bytes, 0x3C, 0xFFFFFF00);
        CHECK(!vnc::ReadPeInfo(FromBytes(bytes), info, vnc::Layout::Auto, &error));
    }
    {
        auto bytes = mapped.Bytes();
        fixture::Put<std::uint32_t>(bytes, 0x80, 0x12345678);
        CHECK(!vnc::ReadPeInfo(FromBytes(bytes), info, vnc::Layout::Auto, &error));
    }
    {
        auto bytes = mapped.Bytes();
        fixture::Put<std::uint16_t>(bytes, 0x84, 0x1234);
        CHECK(!vnc::ReadPeInfo(FromBytes(bytes), info, vnc::Layout::Auto, &error));
    }
    {
        auto bytes = mapped.Bytes();
        fixture::Put<std::uint16_t>(bytes, 0x86, 0);
        CHECK(!vnc::ReadPeInfo(FromBytes(bytes), info, vnc::Layout::Auto, &error));
    }
    {

        auto bytes = mapped.Bytes();
        fixture::Put<std::uint16_t>(bytes, 0x94, 8);
        CHECK(!vnc::ReadPeInfo(FromBytes(bytes), info, vnc::Layout::Auto, &error));
    }
    {

        auto bytes = mapped.Bytes();
        fixture::Put<std::uint32_t>(bytes, 0x98 + 60, 0x4000);
        CHECK(!vnc::ReadPeInfo(FromBytes(bytes), info, vnc::Layout::Auto, &error));
    }
    {

        auto bytes = mapped.Bytes();
        fixture::Put<std::uint32_t>(bytes, 0x98 + 60, 0x9000);
        CHECK(!vnc::ReadPeInfo(FromBytes(bytes), info, vnc::Layout::Auto, &error));
    }
    {

        auto bytes = mapped.Bytes();
        constexpr std::size_t table = 0x80 + 24 + 0xF0;
        fixture::Put<std::uint32_t>(bytes, table + 12, 0x4000);
        CHECK(!vnc::ReadPeInfo(FromBytes(bytes), info, vnc::Layout::Auto, &error));
    }
    {

        auto bytes = raw.Bytes();
        constexpr std::size_t table = 0x80 + 24 + 0xF0;
        fixture::Put<std::uint32_t>(bytes, table + 40 + 20, 0x9000);
        CHECK(!vnc::ReadPeInfo(FromBytes(bytes), info, vnc::Layout::Auto, &error));
    }

    CHECK(vnc::Sections(mapped).size() == 2);
    CHECK(vnc::Sections(FromBytes(std::vector<std::uint8_t>{}), vnc::Layout::Auto).empty());

    std::string first;
    CHECK(vnc::ComputeFingerprint(mapped, first));
    CHECK(first.size() == 64);
    CHECK(std::all_of(first.begin(), first.end(), [](char ch) {
        return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f');
    }));
    std::string second;
    CHECK(vnc::ComputeFingerprint(fixture::MakeMappedPe(), second));
    CHECK(first == second);

    auto changed = mapped.Bytes();
    changed[0x2050] ^= 0xFF;
    std::string third;
    CHECK(vnc::ComputeFingerprint(FromBytes(std::move(changed)), third));
    CHECK(third != first);

    std::string raw_fingerprint;
    CHECK(vnc::ComputeFingerprint(raw, raw_fingerprint));
    CHECK(raw_fingerprint == first);

    CHECK(!vnc::ComputeFingerprint(FromBytes(std::vector<std::uint8_t>{1, 2}), first));
    CHECK(!vnc::Sections(FromBytes(std::vector<std::uint8_t>{1, 2})).size());

    return 0;
}
