#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winioctl.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "vnc/proto.h"
#include "vnc/reader.hpp"

namespace vnc {

class Driver {
public:
    Driver() = default;
    ~Driver() { Close(); }

    Driver(const Driver&) = delete;
    Driver& operator=(const Driver&) = delete;

    Driver(Driver&& other) noexcept : handle_(other.handle_), error_(other.error_) {
        other.handle_ = INVALID_HANDLE_VALUE;
        other.error_ = 0;
    }

    Driver& operator=(Driver&& other) noexcept {
        if (this != &other) {
            Close();
            handle_ = other.handle_;
            error_ = other.error_;
            other.handle_ = INVALID_HANDLE_VALUE;
            other.error_ = 0;
        }
        return *this;
    }

    [[nodiscard]] static std::optional<Driver> Open(
        const wchar_t* device = L"\\\\.\\VncDrv");

    [[nodiscard]] static std::optional<Driver> Open(const wchar_t* device,
                                                    std::string* error);

    void Close() noexcept;

    [[nodiscard]] bool IsOpen() const noexcept { return handle_ != INVALID_HANDLE_VALUE; }
    [[nodiscard]] DWORD LastError() const noexcept { return error_; }
    [[nodiscard]] bool LastFailed() const noexcept { return error_ != 0; }

    [[nodiscard]] bool Read(std::uint32_t pid, std::uint64_t address, void* destination,
                            std::size_t size) const noexcept;

    [[nodiscard]] bool Write(std::uint32_t pid, std::uint64_t address, const void* source,
                             std::size_t size) const noexcept;

    [[nodiscard]] std::optional<std::uint64_t> ModuleBase(std::uint32_t pid,
                                                          std::wstring_view module) const noexcept;

    [[nodiscard]] std::optional<std::uint64_t> ModuleBase(std::uint32_t pid,
                                                          std::wstring_view module,
                                                          std::string* error) const noexcept;

private:
    HANDLE handle_ = INVALID_HANDLE_VALUE;
    mutable DWORD error_ = 0;
};

class ProcessReader final : public IReader {
public:
    using IReader::Read;
    using IReader::Write;

    static constexpr std::uint64_t kMaxUserAddress = 0x00007FFF'FFFF'FFFFull;

    explicit ProcessReader(Driver& driver, std::uint32_t pid) noexcept
        : driver_(driver), pid_(pid) {}

    [[nodiscard]] bool Read(std::uint64_t offset, void* destination,
                            std::size_t size) const noexcept override {
        return driver_.Read(pid_, offset, destination, size);
    }

    bool Write(std::uint64_t offset, const void* source, std::size_t size) const noexcept override {
        return driver_.Write(pid_, offset, source, size);
    }

    [[nodiscard]] std::uint64_t Base() const noexcept override { return 0; }
    [[nodiscard]] std::uint64_t Size() const noexcept override { return kMaxUserAddress; }
    [[nodiscard]] bool IsOpen() const noexcept override { return driver_.IsOpen(); }

    [[nodiscard]] ShiftedReader Module(std::uint64_t module_base) const {
        return ShiftedReader(*this, module_base);
    }

    [[nodiscard]] std::uint32_t Pid() const noexcept { return pid_; }

private:
    Driver& driver_;
    std::uint32_t pid_;
};

}
