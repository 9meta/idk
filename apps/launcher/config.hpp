#pragma once

#include "platform.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace worship {

class Config {
public:
    static constexpr const char* kDefaultApi = "http://127.0.0.1:8080/api/verify";
    static constexpr const char* kDefaultScripts = "https://tu-servidor.example/scripts/";

    [[nodiscard]] bool Parse(int argc, wchar_t** argv, std::wstring& error);

    [[nodiscard]] const std::optional<platform::Endpoint>& Endpoint() const {
        return endpoint_;
    }
    [[nodiscard]] const std::wstring& ScriptsBase() const { return scripts_base_; }
    [[nodiscard]] const std::wstring& ApiSource() const { return api_source_; }
    [[nodiscard]] bool ShowHelp() const { return show_help_; }

    [[nodiscard]] std::wstring LoaderUrl(std::wstring_view id) const;

private:
    [[nodiscard]] bool ApplyApi(std::string_view utf8, std::wstring& error);
    [[nodiscard]] bool ApplyScripts(std::string_view utf8, std::wstring& error);

    std::optional<platform::Endpoint> endpoint_;
    std::wstring scripts_base_;
    std::wstring api_source_;
    bool show_help_ = false;
};

}
