#include "check.hpp"
#include "fixtures.hpp"
#include "vnc/sso_string.hpp"

#include <cstdint>
#include <string>
#include <vector>

int main() {
    const auto object = fixture::MakeSsoObject();
    CHECK(vnc::ReadSsoString(object, 0).value() == "inline");
    CHECK(vnc::ReadSsoString(object, 64).value() == "heap!");

    {
        std::vector<std::uint8_t> bytes(0x1100, 0);
        fixture::PutBytes(bytes, 0x1060, "base!", 5);
        fixture::Put<std::uint64_t>(bytes, 0x1040, 0x1060);
        fixture::Put<std::uint64_t>(bytes, 0x1050, 5);
        fixture::Put<std::uint64_t>(bytes, 0x1058, 32);
        const vnc::FileReader reader(std::move(bytes));
        const vnc::ShiftedReader shifted(reader, 0x1000);
        CHECK(shifted.Base() == 0x1000);
        CHECK(vnc::ReadSsoString(shifted, 64).value() == "base!");
    }

    {
        std::vector<std::uint8_t> inline_only(64, 0);
        fixture::PutBytes(inline_only, 0, "inline", 6);
        fixture::Put<std::uint64_t>(inline_only, 16, 6);
        fixture::Put<std::uint64_t>(inline_only, 24, 15);
        const vnc::FileReader reader(std::move(inline_only));
        CHECK(vnc::ReadSsoString(reader, 0).value() == "inline");
    }

    const auto closed = vnc::FileReader{};
    CHECK(!vnc::ReadSsoString(closed, 0).has_value());

    CHECK(!vnc::ReadSsoString(object, object.Size() - 8).has_value());

    {
        std::vector<std::uint8_t> bytes(32, 0);
        fixture::Put<std::uint64_t>(bytes, 16, 10);
        fixture::Put<std::uint64_t>(bytes, 24, 5);
        const vnc::FileReader reader(std::move(bytes));
        CHECK(!vnc::ReadSsoString(reader, 0).has_value());
    }

    {
        std::vector<std::uint8_t> bytes(32, 0);
        fixture::Put<std::uint64_t>(bytes, 16, 0);
        fixture::Put<std::uint64_t>(bytes, 24, 32);
        const vnc::FileReader reader(std::move(bytes));
        CHECK(!vnc::ReadSsoString(reader, 0).has_value());
    }
    {
        std::vector<std::uint8_t> bytes(32, 0);
        fixture::Put<std::uint64_t>(bytes, 16, 4097);
        fixture::Put<std::uint64_t>(bytes, 24, 4097);
        const vnc::FileReader reader(std::move(bytes));
        CHECK(!vnc::ReadSsoString(reader, 0).has_value());
    }

    {
        std::vector<std::uint8_t> bytes(0x80, 0);
        fixture::Put<std::uint64_t>(bytes, 16, 5);
        fixture::Put<std::uint64_t>(bytes, 24, 32);
        fixture::Put<std::uint64_t>(bytes, 0, 0);
        const vnc::FileReader reader(std::move(bytes));
        const vnc::ShiftedReader base(reader, 0x40);
        CHECK(!vnc::ReadSsoString(base, 0).has_value());
    }

    return 0;
}
