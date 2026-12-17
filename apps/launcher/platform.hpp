#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace worship::platform {

[[nodiscard]] std::string_view ToHex(std::uint64_t value);

[[nodiscard]] std::string ToUtf8(const std::wstring& text);
[[nodiscard]] std::wstring FromUtf8(std::string_view text);

[[nodiscard]] std::string JsonEscape(std::string_view text);

[[nodiscard]] std::wstring MachineHwid();

[[nodiscard]] bool SetClipboardText(HWND owner, const std::wstring& text);

[[nodiscard]] std::wstring ClipboardText(HWND owner);

struct Endpoint {
    bool tls = false;
    std::wstring host;
    INTERNET_PORT port = 80;
    std::wstring path = L"/";
};

[[nodiscard]] std::optional<Endpoint> ParseEndpoint(std::string_view utf8);

}
