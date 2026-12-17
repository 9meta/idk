#include "settings.hpp"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string_view>

#include <windows.h>
#include <shlobj.h>

namespace worship {
namespace {

constexpr const char* kFileName = "launcher.ini";

bool ParseBool(std::string_view value) {
    return value == "1" || value == "true" || value == "yes";
}

}

void Settings::Sanitize() {
    intensity = std::clamp(intensity, 0, 100);
    theme = std::clamp(theme, 0, 1);
    language = std::clamp(language, 0, 1);
}

std::filesystem::path SettingsPath() {
    std::wstring base;
    if (PWSTR raw = nullptr; SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &raw))) {
        base = raw;
        CoTaskMemFree(raw);
    }
    if (base.empty()) {
        std::wstring module(MAX_PATH, L'\0');
        const DWORD length =
            GetModuleFileNameW(nullptr, module.data(), static_cast<DWORD>(module.size()));
        module.resize(length);
        std::filesystem::path directory = std::filesystem::path(module).parent_path();
        return directory / kFileName;
    }
    return std::filesystem::path(base) / L"Worship" / kFileName;
}

void LoadSettings(Settings& settings) {
    std::ifstream input(SettingsPath());
    if (!input) return;

    std::string line;
    while (std::getline(input, line)) {
        const auto equals = line.find('=');
        if (equals == std::string::npos) continue;
        const std::string_view key(line.data(), equals);
        const std::string_view value(line.data() + equals + 1, line.size() - equals - 1);

        if (key == "intensity") {
            settings.intensity = std::atoi(std::string(value).c_str());
        } else if (key == "theme") {
            settings.theme = std::atoi(std::string(value).c_str());
        } else if (key == "language") {
            settings.language = std::atoi(std::string(value).c_str());
        } else if (key == "compact") {
            settings.compact = ParseBool(value);
        } else if (key == "quiet") {
            settings.quietNotifications = ParseBool(value);
        } else if (key == "reduced_motion") {
            settings.reducedMotion = ParseBool(value);
        }
    }
    settings.Sanitize();
}

bool SaveSettings(const Settings& settings, std::string* error) {
    Settings copy = settings;
    copy.Sanitize();

    const auto path = SettingsPath();
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    if (ec) {
        if (error != nullptr) *error = "create_directories: " + ec.message();
        return false;
    }

    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        if (error != nullptr) *error = "cannot open " + path.string();
        return false;
    }
    output << "intensity=" << copy.intensity << '\n'
           << "theme=" << copy.theme << '\n'
           << "language=" << copy.language << '\n'
           << "compact=" << (copy.compact ? 1 : 0) << '\n'
           << "quiet=" << (copy.quietNotifications ? 1 : 0) << '\n'
           << "reduced_motion=" << (copy.reducedMotion ? 1 : 0) << '\n';
    output.flush();
    if (!output.good()) {
        if (error != nullptr) *error = "failed to write preferences";
        return false;
    }
    return true;
}

}
