#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <type_traits>
#include <vector>

namespace vnc {

class IReader {
public:
    virtual ~IReader() = default;

    IReader(const IReader&) = delete;
    IReader& operator=(const IReader&) = delete;
    IReader(IReader&&) = default;
    IReader& operator=(IReader&&) = default;

    [[nodiscard]] virtual bool Read(std::uint64_t offset, void* destination,
                                    std::size_t size) const = 0;
    virtual bool Write(std::uint64_t offset, const void* source, std::size_t size) const = 0;

    [[nodiscard]] virtual std::uint64_t Base() const noexcept = 0;
    [[nodiscard]] virtual std::uint64_t Size() const noexcept = 0;
    [[nodiscard]] virtual bool IsOpen() const noexcept = 0;
    [[nodiscard]] virtual bool IsWritable() const noexcept { return true; }

    template <class T>
    [[nodiscard]] bool Read(std::uint64_t offset, T& value) const {
        static_assert(std::is_trivially_copyable_v<T>);
        return Read(offset, &value, sizeof(T));
    }

    template <class T>
    bool Write(std::uint64_t offset, const T& value) const {
        static_assert(std::is_trivially_copyable_v<T>);
        return Write(offset, &value, sizeof(T));
    }

protected:
    IReader() = default;
};

class ShiftedReader final : public IReader {
public:
    using IReader::Read;
    using IReader::Write;

    ShiftedReader(const IReader& inner, std::uint64_t shift) : inner_(inner), shift_(shift) {}

    [[nodiscard]] bool Read(std::uint64_t offset, void* destination,
                            std::size_t size) const override {
        if (offset > Span() || size > Span() - offset) return false;
        return inner_.Read(shift_ + offset, destination, size);
    }

    bool Write(std::uint64_t offset, const void* source, std::size_t size) const override {
        if (offset > Span() || size > Span() - offset) return false;
        return inner_.Write(shift_ + offset, source, size);
    }

    [[nodiscard]] std::uint64_t Base() const noexcept override { return inner_.Base() + shift_; }
    [[nodiscard]] std::uint64_t Size() const noexcept override { return Span(); }
    [[nodiscard]] bool IsOpen() const noexcept override {
        return inner_.IsOpen() && shift_ <= inner_.Size();
    }
    [[nodiscard]] bool IsWritable() const noexcept override { return inner_.IsWritable(); }

private:
    [[nodiscard]] std::uint64_t Span() const noexcept {
        const auto size = inner_.Size();
        return shift_ <= size ? size - shift_ : 0;
    }

    const IReader& inner_;
    std::uint64_t shift_;
};

class FileReader final : public IReader {
public:
    using IReader::Read;
    using IReader::Write;

    FileReader() = default;
    FileReader(FileReader&&) noexcept = default;
    FileReader& operator=(FileReader&&) noexcept = default;
    explicit FileReader(std::vector<std::uint8_t> bytes);
    explicit FileReader(std::span<const std::uint8_t> bytes);

    [[nodiscard]] static FileReader FromFile(const std::filesystem::path& path);

    [[nodiscard]] bool SaveAs(const std::filesystem::path& path) const;

    [[nodiscard]] bool Read(std::uint64_t offset, void* destination,
                            std::size_t size) const override;
    bool Write(std::uint64_t offset, const void* source, std::size_t size) const override;

    [[nodiscard]] std::uint64_t Base() const noexcept override { return 0; }
    [[nodiscard]] std::uint64_t Size() const noexcept override {
        return static_cast<std::uint64_t>(bytes_.size());
    }
    [[nodiscard]] bool IsOpen() const noexcept override { return open_; }

    [[nodiscard]] const std::vector<std::uint8_t>& Bytes() const noexcept { return bytes_; }

    static constexpr std::uint64_t kMaxFileBytes = 1ull << 31;

private:
    mutable std::vector<std::uint8_t> bytes_;
    bool open_ = false;
};

}
