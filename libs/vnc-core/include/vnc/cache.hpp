#pragma once

#include "vnc/reader.hpp"

#include <cstddef>
#include <cstdint>
#include <list>
#include <mutex>
#include <unordered_map>
#include <vector>

namespace vnc {

struct CacheStats {
    std::uint64_t hits = 0;
    std::uint64_t misses = 0;
    std::uint64_t evictions = 0;
};

class BlockCache final : public IReader {
public:
    using IReader::Read;
    using IReader::Write;

    BlockCache(const IReader& inner, std::size_t block_size = 0x1000,
               std::size_t max_blocks = 32);

    [[nodiscard]] bool Read(std::uint64_t offset, void* destination,
                            std::size_t size) const override;
    bool Write(std::uint64_t offset, const void* source, std::size_t size) const override;

    [[nodiscard]] std::uint64_t Base() const noexcept override { return inner_.Base(); }
    [[nodiscard]] std::uint64_t Size() const noexcept override { return inner_.Size(); }
    [[nodiscard]] bool IsOpen() const noexcept override { return inner_.IsOpen(); }
    [[nodiscard]] bool IsWritable() const noexcept override { return inner_.IsWritable(); }

    [[nodiscard]] CacheStats Stats() const;
    void Invalidate() const;
    void Invalidate(std::uint64_t offset, std::size_t size) const;

    [[nodiscard]] std::size_t BlockSize() const noexcept { return block_size_; }
    [[nodiscard]] std::size_t MaxBlocks() const noexcept { return max_blocks_; }

private:
    using Block = std::vector<std::uint8_t>;

    [[nodiscard]] bool LoadBlock(std::uint64_t index, const Block*& block) const;
    void Touch(std::uint64_t index) const;
    void Drop(std::uint64_t index) const;
    void DropRange(std::uint64_t offset, std::size_t size) const;

    const IReader& inner_;
    std::size_t block_size_;
    std::size_t max_blocks_;

    mutable std::mutex mutex_;
    mutable std::list<std::uint64_t> order_;
    mutable std::unordered_map<std::uint64_t, std::pair<Block, std::list<std::uint64_t>::iterator>>
        blocks_;
    mutable CacheStats stats_;
};

}
