#include "config.hpp"

#include <algorithm>
#include <cstdlib>
#include <cwchar>
#include <optional>
#include <string>
#include <string_view>

namespace worship {

bool Config::ApplyApi(std::string_view utf8, std::wstring& error) {
    const auto endpoint = platform::ParseEndpoint(utf8);
    if (!endpoint) {
        error = L"Invalid API endpoint: expected https://host[:port]/path";
        return false;
    }
    endpoint_ = *endpoint;
    api_source_ = platform::FromUtf8(utf8);
    return true;
}

bool Config::ApplyScripts(std::string_view utf8, std::wstring& error) {
    if (utf8.empty()) {
        error = L"Empty scripts base";
        return false;
    }
    std::wstring base = platform::FromUtf8(utf8);
    if (base.empty()) {
        error = L"Scripts base is not valid UTF-8";
        return false;
    }
    if (base.back() != L'/') base.push_back(L'/');
    scripts_base_ = std::move(base);
    return true;
}

bool Config::Parse(int argc, wchar_t** argv, std::wstring& error) {
    std::optional<std::string> api;
    std::optional<std::string> scripts;

    for (int index = 1; index < argc; ++index) {
        const std::wstring_view argument(argv[index]);
        if (argument.rfind(L"/api:", 0) == 0) {
            api = platform::ToUtf8(std::wstring(argument.substr(5)));
        } else if (argument.rfind(L"/scripts:", 0) == 0) {
            scripts = platform::ToUtf8(std::wstring(argument.substr(9)));
        } else if (argument == L"/?" || argument == L"/help") {
            show_help_ = true;
        }
    }

    if (!api) {
        if (const wchar_t* env = _wgetenv(L"WORSHIP_API")) api = platform::ToUtf8(env);
    }
    if (!scripts) {
        if (const wchar_t* env = _wgetenv(L"WORSHIP_SCRIPTS")) scripts = platform::ToUtf8(env);
    }

    if (!ApplyApi(api.value_or(kDefaultApi), error)) return false;
    if (!ApplyScripts(scripts.value_or(kDefaultScripts), error)) return false;
    return true;
}

std::wstring Config::LoaderUrl(std::wstring_view id) const {
    return scripts_base_ + std::wstring(id) + L".luau";
}

}
