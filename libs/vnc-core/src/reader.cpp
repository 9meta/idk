#include "vnc/reader.hpp"

#include <algorithm>
#include <fstream>
#include <limits>

namespace vnc {
namespace {

bool Fits(std::uint64_t offset, std::size_t size, std::size_t total) {
    return offset <= static_cast<std::uint64_t>(total) &&
           size <= total - static_cast<std::size_t>(offset);
}

}

FileReader::FileReader(std::vector<std::uint8_t> bytes)
    : bytes_(std::move(bytes)), open_(true) {}

FileReader::FileReader(std::span<const std::uint8_t> bytes)
    : bytes_(bytes.begin(), bytes.end()), open_(true) {}

FileReader FileReader::FromFile(const std::filesystem::path& path) {
    std::error_code ec;
    const auto length = std::filesystem::file_size(path, ec);
    if (ec || length == 0 || length > kMaxFileBytes) return {};

    std::ifstream input(path, std::ios::binary);
    if (!input) return {};

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
    if (!input.read(reinterpret_cast<char*>(bytes.data()),
                    static_cast<std::streamsize>(bytes.size())))
        return {};

    return FileReader(std::move(bytes));
}

bool FileReader::SaveAs(const std::filesystem::path& path) const {
    if (!open_) return false;
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) return false;
    output.write(reinterpret_cast<const char*>(bytes_.data()),
                 static_cast<std::streamsize>(bytes_.size()));
    output.flush();
    return output.good();
}

bool FileReader::Read(std::uint64_t offset, void* destination,
                      std::size_t size) const {
    if (!open_ || (destination == nullptr && size != 0) ||
        !Fits(offset, size, bytes_.size()))
        return false;
    if (size != 0)
        std::copy_n(bytes_.data() + static_cast<std::size_t>(offset), size,
                    static_cast<std::uint8_t*>(destination));
    return true;
}

bool FileReader::Write(std::uint64_t offset, const void* source,
                       std::size_t size) const {
    if (!open_ || (source == nullptr && size != 0) ||
        !Fits(offset, size, bytes_.size()))
        return false;
    if (size != 0)
        std::copy_n(static_cast<const std::uint8_t*>(source), size,
                    bytes_.data() + static_cast<std::size_t>(offset));
    return true;
}

}
