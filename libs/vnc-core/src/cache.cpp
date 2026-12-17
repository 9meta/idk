#include "vnc/cache.hpp"

#include <algorithm>
#include <cstring>
#include <utility>

namespace vnc {

BlockCache::BlockCache(const IReader& inner, std::size_t block_size, std::size_t max_blocks)
    : inner_(inner), block_size_(std::max<std::size_t>(block_size, 1)),
      max_blocks_(std::max<std::size_t>(max_blocks, 1)) {}

bool BlockCache::LoadBlock(std::uint64_t index, const Block*& block) const {
    const auto found = blocks_.find(index);
    if (found != blocks_.end()) {
        block = &found->second.first;
        ++stats_.hits;
        return true;
    }

    if (!blocks_.empty() && blocks_.size() >= max_blocks_) {
        const std::uint64_t victim = order_.back();
        order_.pop_back();
        blocks_.erase(victim);
        ++stats_.evictions;
    }

    const std::uint64_t offset = index * block_size_;
    const std::uint64_t total = inner_.Size();
    if (offset >= total) return false;

    const auto amount = static_cast<std::size_t>(
        std::min<std::uint64_t>(block_size_, total - offset));
    Block data(amount);
    if (!inner_.Read(offset, data.data(), amount)) return false;

    auto [entry, inserted] =
        blocks_.emplace(index, std::make_pair(std::move(data), order_.end()));
    (void)inserted;
    order_.push_front(index);
    entry->second.second = order_.begin();
    ++stats_.misses;
    block = &entry->second.first;
    return true;
}

void BlockCache::Touch(std::uint64_t index) const {
    const auto found = blocks_.find(index);
    if (found == blocks_.end()) return;
    order_.splice(order_.begin(), order_, found->second.second);
}

void BlockCache::Drop(std::uint64_t index) const {
    const auto found = blocks_.find(index);
    if (found == blocks_.end()) return;
    order_.erase(found->second.second);
    blocks_.erase(found);
}

bool BlockCache::Read(std::uint64_t offset, void* destination, std::size_t size) const {
    if (!inner_.IsOpen() || (destination == nullptr && size != 0)) return false;
    if (offset > inner_.Size() || size > inner_.Size() - offset) return false;
    if (size == 0) return true;

    std::lock_guard<std::mutex> lock(mutex_);
    auto* cursor = static_cast<std::uint8_t*>(destination);
    std::size_t done = 0;

    while (done < size) {
        const std::uint64_t absolute = offset + done;
        const std::uint64_t index = absolute / block_size_;
        const std::size_t inside = static_cast<std::size_t>(absolute % block_size_);

        const Block* block = nullptr;
        if (!LoadBlock(index, block)) return false;

        const std::size_t amount = std::min(size - done, block->size() - inside);
        std::memcpy(cursor + done, block->data() + inside, amount);
        Touch(index);
        done += amount;
    }
    return true;
}

bool BlockCache::Write(std::uint64_t offset, const void* source, std::size_t size) const {
    if ((source == nullptr && size != 0) || !inner_.IsOpen()) return false;
    if (!inner_.Write(offset, source, size)) return false;

    std::lock_guard<std::mutex> lock(mutex_);
    DropRange(offset, size);
    return true;
}

CacheStats BlockCache::Stats() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return stats_;
}

void BlockCache::Invalidate() const {
    std::lock_guard<std::mutex> lock(mutex_);
    blocks_.clear();
    order_.clear();
}

void BlockCache::Invalidate(std::uint64_t offset, std::size_t size) const {
    std::lock_guard<std::mutex> lock(mutex_);
    DropRange(offset, size);
}

void BlockCache::DropRange(std::uint64_t offset, std::size_t size) const {
    if (size == 0) return;
    const std::uint64_t first = offset / block_size_;
    const std::uint64_t last = (offset + size - 1) / block_size_;
    for (std::uint64_t index = first; index <= last; ++index) Drop(index);
}

}
