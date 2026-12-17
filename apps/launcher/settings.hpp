#pragma once

#include <filesystem>
#include <string>

namespace worship {

struct Settings {
    int intensity = 64;
    int theme = 0;
    bool compact = false;
    bool quietNotifications = false;
    bool reducedMotion = false;
    int language = 0;

    void Sanitize();
};

[[nodiscard]] std::filesystem::path SettingsPath();
void LoadSettings(Settings& settings);
[[nodiscard]] bool SaveSettings(const Settings& settings, std::string* error = nullptr);

}
