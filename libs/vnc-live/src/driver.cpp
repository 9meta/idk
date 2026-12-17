#include "vnc/win32/driver.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <system_error>
#include <vector>

namespace vnc {
namespace {

void SetError(std::string* error, DWORD code) {
    if (error == nullptr) return;
    *error = "Win32 error " + std::to_string(code) + ": " +
             std::system_category().message(static_cast<int>(code));
}

VNC_REQ MakeRequest(std::uint32_t pid, std::uint64_t address, std::uint64_t size,
                    std::uint32_t flags) {
    VNC_REQ request{};
    request.magic = VNC_MAGIC;
    request.ver = VNC_VER;
    request.pid = pid;
    request.flags = flags;
    request.addr = address;
    request.size = size;
    return request;
}

}

std::optional<Driver> Driver::Open(const wchar_t* device) { return Open(device, nullptr); }

std::optional<Driver> Driver::Open(const wchar_t* device, std::string* error) {
    Driver driver;
    driver.handle_ = CreateFileW(device, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                                FILE_ATTRIBUTE_NORMAL, nullptr);
    if (driver.handle_ == INVALID_HANDLE_VALUE) {
        driver.error_ = GetLastError();
        SetError(error, driver.error_);
        return std::nullopt;
    }
    return driver;
}

void Driver::Close() noexcept {
    if (handle_ != INVALID_HANDLE_VALUE) {
        CloseHandle(handle_);
        handle_ = INVALID_HANDLE_VALUE;
    }
}

bool Driver::Read(std::uint32_t pid, std::uint64_t address, void* destination,
                  std::size_t size) const noexcept {
    error_ = 0;
    if (!IsOpen()) {
        error_ = ERROR_INVALID_HANDLE;
        return false;
    }
    if (destination == nullptr && size != 0) {
        error_ = ERROR_INVALID_PARAMETER;
        return false;
    }

    auto* cursor = static_cast<std::uint8_t*>(destination);
    std::size_t done = 0;
    while (done < size) {
        const auto chunk =
            static_cast<std::uint32_t>(std::min<std::size_t>(size - done, VNC_MAX_XFER));
        VNC_REQ request = MakeRequest(pid, address + done, chunk, VNC_FLAG_NONE);

        DWORD returned = 0;
        if (!DeviceIoControl(handle_, IOCTL_VNC_READ, &request, sizeof(request), cursor + done,
                             chunk, &returned, nullptr)) {
            error_ = GetLastError();
            return false;
        }
        if (returned != chunk) {
            error_ = ERROR_INVALID_DATA;
            return false;
        }
        done += chunk;
    }
    return true;
}

bool Driver::Write(std::uint32_t pid, std::uint64_t address, const void* source,
                   std::size_t size) const noexcept {
    error_ = 0;
    if (!IsOpen()) {
        error_ = ERROR_INVALID_HANDLE;
        return false;
    }
    if (source == nullptr && size != 0) {
        error_ = ERROR_INVALID_PARAMETER;
        return false;
    }

    const auto* cursor = static_cast<const std::uint8_t*>(source);
    std::size_t done = 0;
    while (done < size) {
        const auto chunk =
            static_cast<std::uint32_t>(std::min<std::size_t>(size - done, VNC_MAX_XFER));
        std::array<std::uint8_t, sizeof(VNC_REQ) + VNC_MAX_XFER> buffer{};
        VNC_REQ request = MakeRequest(pid, address + done, chunk, VNC_FLAG_NONE);
        std::memcpy(buffer.data(), &request, sizeof(request));
        std::memcpy(buffer.data() + sizeof(request), cursor + done, chunk);

        DWORD returned = 0;
        if (!DeviceIoControl(handle_, IOCTL_VNC_WRITE, buffer.data(),
                             static_cast<DWORD>(sizeof(request) + chunk), nullptr, 0, &returned,
                             nullptr)) {
            error_ = GetLastError();
            return false;
        }
        done += chunk;
    }
    return true;
}

std::optional<std::uint64_t> Driver::ModuleBase(std::uint32_t pid, std::wstring_view module) const noexcept {
    return ModuleBase(pid, module, nullptr);
}

std::optional<std::uint64_t> Driver::ModuleBase(std::uint32_t pid, std::wstring_view module,
                                                std::string* error) const noexcept {
    error_ = 0;
    if (!IsOpen()) {
        error_ = ERROR_INVALID_HANDLE;
        SetError(error, error_);
        return std::nullopt;
    }
    if (module.empty() || module.size() > VNC_MAX_MODULE_CHARS) {
        error_ = ERROR_INVALID_PARAMETER;
        SetError(error, error_);
        return std::nullopt;
    }

    const std::size_t name_bytes = module.size() * sizeof(wchar_t);
    std::vector<std::uint8_t> buffer(sizeof(VNC_REQ) + name_bytes);
    const VNC_REQ request =
        MakeRequest(pid, 0, static_cast<std::uint64_t>(name_bytes), VNC_FLAG_NONE);
    std::memcpy(buffer.data(), &request, sizeof(request));
    std::memcpy(buffer.data() + sizeof(request), module.data(), name_bytes);

    std::uint64_t base = 0;
    DWORD returned = 0;
    if (!DeviceIoControl(handle_, IOCTL_VNC_GET_BASE, buffer.data(),
                         static_cast<DWORD>(buffer.size()), &base, sizeof(base), &returned,
                         nullptr)) {
        error_ = GetLastError();
        SetError(error, error_);
        return std::nullopt;
    }
    if (returned != sizeof(base) || base == 0) {
        error_ = ERROR_INVALID_DATA;
        SetError(error, error_);
        return std::nullopt;
    }
    return base;
}

}
