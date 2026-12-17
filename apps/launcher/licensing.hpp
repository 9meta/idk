#pragma once

#include "platform.hpp"

#include <atomic>
#include <string>
#include <thread>
#include <windows.h>

namespace worship {

inline constexpr UINT WM_VERIFY_DONE = WM_APP + 10;

struct VerifyOutcome {
    bool ok = false;

    std::wstring message;

    std::wstring loader;
};

class LicenseClient {
public:
    LicenseClient(HWND target, UINT message) : target_(target), message_(message) {}
    ~LicenseClient() { Shutdown(); }

    LicenseClient(const LicenseClient&) = delete;
    LicenseClient& operator=(const LicenseClient&) = delete;

    [[nodiscard]] bool Busy() const { return busy_.load(std::memory_order_relaxed); }

    void Start(platform::Endpoint endpoint, std::wstring key, std::wstring hwid,
               std::wstring script_id, std::wstring loader);
    void Shutdown();

private:
    [[nodiscard]] static bool Post(platform::Endpoint endpoint, std::string_view body,
                                   std::string& response, std::wstring& message);

    HWND target_;
    UINT message_;
    std::jthread worker_;
    std::atomic<bool> busy_{false};
};

}
