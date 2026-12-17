#include "check.hpp"
#include "vnc/cache.hpp"
#include "vnc/reader.hpp"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

class CountingReader final : public vnc::IReader {
public:
    explicit CountingReader(std::size_t size) : bytes_(size) {
        for (std::size_t index = 0; index < size; ++index)
            bytes_[index] = static_cast<std::uint8_t>(index & 0xFF);
    }

    [[nodiscard]] bool Read(std::uint64_t offset, void* destination,
                            std::size_t size) const override {
        ++reads;
        if (offset > bytes_.size() || size > bytes_.size() - offset) return false;
        if (size != 0) std::memcpy(destination, bytes_.data() + offset, size);
        return true;
    }

    bool Write(std::uint64_t offset, const void* source, std::size_t size) const override {
        if (offset > bytes_.size() || size > bytes_.size() - offset) return false;
        if (size != 0) std::memcpy(bytes_.data() + offset, source, size);
        return true;
    }

    [[nodiscard]] std::uint64_t Base() const noexcept override { return 0; }
    [[nodiscard]] std::uint64_t Size() const noexcept override { return bytes_.size(); }
    [[nodiscard]] bool IsOpen() const noexcept override { return true; }

    mutable std::uint64_t reads = 0;

private:
    mutable std::vector<std::uint8_t> bytes_;
};

}

int main() {
    CountingReader inner(0x6000);
    vnc::BlockCache cache(inner, 0x1000, 4);

    CHECK(cache.IsOpen());
    CHECK(cache.Size() == inner.Size());
    CHECK(cache.BlockSize() == 0x1000);
    CHECK(cache.MaxBlocks() == 4);

    std::vector<std::uint8_t> first(64);
    CHECK(cache.Read(0, first.data(), first.size()));
    CHECK(inner.reads == 1);
    CHECK(first[10] == 10);

    std::vector<std::uint8_t> second(64);
    CHECK(cache.Read(0, second.data(), second.size()));
    CHECK(inner.reads == 1);
    CHECK(second == first);
    CHECK(cache.Stats().hits == 1);
    CHECK(cache.Stats().misses == 1);

    std::vector<std::uint8_t> across(0x1000);
    CHECK(cache.Read(0x800, across.data(), across.size()));
    CHECK(inner.reads == 2);
    CHECK(across.front() == 0x00);
    CHECK(across.back() == 0xFF);

    std::vector<std::uint8_t> tail(16);
    CHECK(cache.Read(inner.Size() - tail.size(), tail.data(), tail.size()));
    CHECK(tail.front() == 0xF0);
    CHECK(tail.back() == 0xFF);

    const auto before = cache.Stats().misses;
    const std::uint8_t nine = 9;
    CHECK(cache.Write(0, &nine, 1));
    std::uint8_t read_back = 0;
    CHECK(cache.Read(0, &read_back, 1));
    CHECK(read_back == 9);
    CHECK(cache.Stats().misses > before);

    cache.Invalidate();
    CHECK(cache.Read(0, &read_back, 1));

    vnc::BlockCache small(inner, 0x1000, 2);
    std::vector<std::uint8_t> scratch(8);
    for (std::uint64_t index = 0; index < 6; ++index)
        CHECK(small.Read(index * 0x1000, scratch.data(), scratch.size()));
    CHECK(small.Stats().evictions >= 4);

    CHECK(cache.Read(0, scratch.data(), 0));
    CHECK(cache.Read(cache.Size(), scratch.data(), 0));
    CHECK(!cache.Read(cache.Size() + 1, scratch.data(), 1));
    CHECK(!cache.Read(cache.Size() - 1, scratch.data(), 2));
    CHECK(!cache.Read(0, nullptr, 1));

    const vnc::FileReader closed;
    const vnc::BlockCache closed_cache(closed);
    CHECK(!closed_cache.IsOpen());
    CHECK(!closed_cache.Read(0, scratch.data(), 1));

    std::vector<std::uint8_t> whole(inner.Size());
    CHECK(cache.Read(0, whole.data(), whole.size()));
    CHECK(whole[0x1800] == 0x00);

    return 0;
}
