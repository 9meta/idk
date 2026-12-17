#pragma once

#include "vnc/cache.hpp"
#include "vnc/pe.hpp"
#include "vnc/reader.hpp"
#include "vnc/win32/driver.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace vnc::app {

class Inspector {
public:
    Inspector() = default;

    void PickFile(void* owner);

    [[nodiscard]] bool OpenFile(const std::filesystem::path& path, std::string& error);

    [[nodiscard]] bool OpenDriver(std::string& error);
    [[nodiscard]] bool DriverOpen() const noexcept { return driver_.has_value(); }

    [[nodiscard]] bool Attach(std::uint32_t pid, std::wstring_view module, std::string& error);

    [[nodiscard]] bool Reload(std::string& error);

    void Reset();

    void Render();

    [[nodiscard]] bool HasImage() const noexcept { return reader_ != nullptr; }
    [[nodiscard]] vnc::Layout Layout() const noexcept { return layout_; }

private:
    enum class Origin { None, File, Process };

    [[nodiscard]] bool Analyze(vnc::IReader& reader, std::string label, std::string& error);
    void CopyFingerprint() const;

    Origin origin_ = Origin::None;
    std::filesystem::path file_;
    std::optional<Driver> driver_;
    std::uint32_t pid_ = 0;
    std::wstring module_;

    vnc::Layout layout_ = vnc::Layout::Auto;
    std::unique_ptr<ProcessReader> process_;
    std::unique_ptr<vnc::ShiftedReader> module_view_;
    std::unique_ptr<vnc::IReader> reader_;
    vnc::PeInfo info_;
    std::string fingerprint_;
    std::string source_label_;
    std::string error_;
    char pid_input_[16] = {};
    char module_input_[128] = {};
};

}
