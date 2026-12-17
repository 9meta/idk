#include "check.hpp"
#include "vnc/reader.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

int main() {

    vnc::FileReader closed;
    CHECK(!closed.IsOpen());
    CHECK(closed.Size() == 0);
    std::uint32_t value = 0;
    CHECK(!closed.Read(0, value));

    vnc::FileReader reader(std::vector<std::uint8_t>{1, 2, 3, 4});
    CHECK(reader.IsOpen());
    CHECK(reader.Size() == 4);
    CHECK(reader.Base() == 0);

    std::array<std::uint8_t, 2> pair{};
    CHECK(reader.Read(2, pair.data(), pair.size()));
    CHECK(pair[0] == 3 && pair[1] == 4);
    CHECK(!reader.Read(3, pair.data(), pair.size()));
    CHECK(!reader.Read(4, pair.data(), pair.size()));
    CHECK(reader.Read(4, pair.data(), 0));
    CHECK(!reader.Read(5, pair.data(), 0));
    CHECK(reader.Read(0, pair.data(), 0));

    const std::uint8_t nine = 9;
    CHECK(reader.Write(0, &nine, 1));
    CHECK(reader.Bytes()[0] == 9);
    CHECK(!reader.Write(4, &nine, 1));

    const auto path = std::filesystem::temp_directory_path() / "vnc-reader-roundtrip.bin";
    CHECK(reader.SaveAs(path));
    const auto loaded = vnc::FileReader::FromFile(path);
    CHECK(loaded.IsOpen());
    CHECK(loaded.Size() == reader.Size());
    CHECK(loaded.Bytes() == reader.Bytes());
    std::filesystem::remove(path);

    CHECK(!vnc::FileReader::FromFile(path).IsOpen());
    const auto empty = std::filesystem::temp_directory_path() / "vnc-reader-empty.bin";
    {
        std::ofstream out(empty, std::ios::binary | std::ios::trunc);
    }
    CHECK(!vnc::FileReader::FromFile(empty).IsOpen());
    std::filesystem::remove(empty);

    const vnc::ShiftedReader shifted(reader, 2);
    CHECK(shifted.IsOpen());
    CHECK(shifted.Size() == 2);
    CHECK(shifted.Base() == 2);
    CHECK(shifted.Read(0, pair.data(), 2));
    CHECK(pair[0] == 3 && pair[1] == 4);
    CHECK(!shifted.Read(1, pair.data(), 2));
    CHECK(!vnc::ShiftedReader(reader, 5).IsOpen());
    CHECK(vnc::ShiftedReader(reader, 4).IsOpen());

    vnc::FileReader empty_bytes(std::vector<std::uint8_t>{});
    CHECK(empty_bytes.IsOpen());
    CHECK(empty_bytes.Size() == 0);
    CHECK(empty_bytes.Read(0, pair.data(), 0));

    return 0;
}
