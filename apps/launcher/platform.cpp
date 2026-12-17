#include "platform.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include <windows.h>

namespace worship::platform {
namespace {

constexpr const wchar_t* kMachineGuidKey =
    L"SOFTWARE\\Microsoft\\Cryptography";
constexpr const wchar_t* kMachineGuidValue = L"MachineGuid";

bool ReadRegistryString(HKEY root, const wchar_t* subkey, const wchar_t* value,
                        std::wstring& out) {
    DWORD type = 0;
    DWORD bytes = 0;
    if (RegGetValueW(root, subkey, value, RRF_RT_REG_SZ, &type, nullptr, &bytes) != ERROR_SUCCESS ||
        bytes < sizeof(wchar_t))
        return false;

    std::vector<wchar_t> buffer(bytes / sizeof(wchar_t) + 1, L'\0');
    DWORD capacity = static_cast<DWORD>(buffer.size() * sizeof(wchar_t));
    if (RegGetValueW(root, subkey, value, RRF_RT_REG_SZ, &type, buffer.data(), &capacity) !=
        ERROR_SUCCESS)
        return false;

    out.assign(buffer.data());
    return true;
}

}

std::string_view ToHex(std::uint64_t value) {
    static thread_local char buffer[17];
    constexpr char digits[] = "0123456789abcdef";
    for (int index = 15; index >= 0; --index) {
        buffer[index] = digits[value & 0xF];
        value >>= 4;
    }
    buffer[16] = '\0';
    return std::string_view(buffer, 16);
}

std::string ToUtf8(const std::wstring& text) {
    if (text.empty()) return {};
    const int length = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                                           nullptr, 0, nullptr, nullptr);
    if (length <= 0) return {};
    std::string out(static_cast<std::size_t>(length), '\0');
    if (WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(),
                            length, nullptr, nullptr) <= 0)
        return {};
    return out;
}

std::wstring FromUtf8(std::string_view text) {
    if (text.empty()) return {};
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(),
                                           static_cast<int>(text.size()), nullptr, 0);
    if (length <= 0) return {};
    std::wstring out(static_cast<std::size_t>(length), L'\0');
    if (MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(),
                            length) <= 0)
        return {};
    return out;
}

std::string JsonEscape(std::string_view text) {
    std::string out;
    out.reserve(text.size() + 8);
    for (const char ch : text) {
        switch (ch) {
        case '\\': out += "\\\\"; break;
        case '"': out += "\\\""; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default: out += ch;
        }
    }
    return out;
}

std::wstring MachineHwid() {
    std::wstring source = L"unknown";
    std::wstring machine_guid;
    if (ReadRegistryString(HKEY_LOCAL_MACHINE, kMachineGuidKey, kMachineGuidValue, machine_guid) &&
        !machine_guid.empty()) {
        source = machine_guid;
    } else {
        DWORD serial = 0;
        if (GetVolumeInformationW(L"C:\\", nullptr, 0, &serial, nullptr, nullptr, nullptr, 0)) {
            source = L"volume-" + std::to_wstring(serial);
        }
    }

    std::uint64_t hash = 0xCBF29CE484222325ull;
    for (const wchar_t code_unit : source) {
        hash ^= static_cast<std::uint64_t>(code_unit & 0xFF);
        hash *= 0x100000001B3ull;
        hash ^= static_cast<std::uint64_t>(code_unit >> 8);
        hash *= 0x100000001B3ull;
    }

    std::wstring out = L"HWID-";
    const std::string hex(ToHex(hash));
    out.append(hex.begin(), hex.end());
    return out;
}

bool SetClipboardText(HWND owner, const std::wstring& text) {
    if (!OpenClipboard(owner)) return false;
    EmptyClipboard();
    const std::size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    bool ok = false;
    if (const HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes)) {
        if (void* destination = GlobalLock(memory)) {
            std::memcpy(destination, text.c_str(), bytes);
            GlobalUnlock(memory);
            ok = SetClipboardData(CF_UNICODETEXT, memory) != nullptr;
        }
        if (!ok) GlobalFree(memory);
    }
    CloseClipboard();
    return ok;
}

std::wstring ClipboardText(HWND owner) {
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT) || !OpenClipboard(owner)) return {};
    std::wstring out;
    if (const HANDLE data = GetClipboardData(CF_UNICODETEXT)) {
        if (const auto* text = static_cast<const wchar_t*>(GlobalLock(data))) {
            out.assign(text);
            GlobalUnlock(data);
        }
    }
    CloseClipboard();
    out.erase(std::remove(out.begin(), out.end(), L'\r'), out.end());
    out.erase(std::remove(out.begin(), out.end(), L'\n'), out.end());
    return out;
}

std::optional<Endpoint> ParseEndpoint(std::string_view utf8) {
    if (utf8.empty()) return std::nullopt;

    Endpoint endpoint;
    if (utf8.rfind("https://", 0) == 0) {
        endpoint.tls = true;
        utf8.remove_prefix(8);
    } else if (utf8.rfind("http://", 0) == 0) {
        utf8.remove_prefix(7);
    }

    const auto slash = utf8.find('/');
    const auto authority = utf8.substr(0, slash);
    endpoint.path = slash == std::string_view::npos
        ? L"/"
        : FromUtf8(utf8.substr(slash));
    if (endpoint.path.empty()) return std::nullopt;

    const auto colon = authority.rfind(':');
    auto host = authority;
    if (colon != std::string_view::npos) {
        host = authority.substr(0, colon);
        const auto port_text = authority.substr(colon + 1);
        if (port_text.empty()) return std::nullopt;
        unsigned long port = 0;
        for (const char ch : port_text) {
            if (!std::isdigit(static_cast<unsigned char>(ch))) return std::nullopt;
            port = port * 10 + static_cast<unsigned long>(ch - '0');
            if (port > 65535) return std::nullopt;
        }
        endpoint.port = static_cast<INTERNET_PORT>(port);
    } else {
        endpoint.port = endpoint.tls ? 443 : 80;
    }

    if (host.empty()) return std::nullopt;
    endpoint.host = FromUtf8(host);

    if (endpoint.path.empty() || endpoint.path.front() != L'/') endpoint.path.insert(0, L"/");
    return endpoint;
}

}
