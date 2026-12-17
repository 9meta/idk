#include "licensing.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace worship {
namespace {

constexpr DWORD kTimeoutMs = 4000;
constexpr std::size_t kMaxResponse = 256 * 1024;

void SkipWhitespace(std::string_view text, std::size_t& cursor) {
    while (cursor < text.size() &&
           std::isspace(static_cast<unsigned char>(text[cursor])) != 0)
        ++cursor;
}

int FindJsonBool(std::string_view body, std::string_view key) {
    const std::string needle = "\"" + std::string(key) + "\"";
    std::size_t cursor = body.find(needle);
    if (cursor == std::string_view::npos) return -1;
    cursor += needle.size();
    SkipWhitespace(body, cursor);
    if (cursor >= body.size() || body[cursor] != ':') return -1;
    ++cursor;
    SkipWhitespace(body, cursor);
    if (body.compare(cursor, 4, "true") == 0) return 1;
    if (body.compare(cursor, 5, "false") == 0) return 0;
    return -1;
}

std::wstring FindJsonString(std::string_view body, std::string_view key) {
    const std::string needle = "\"" + std::string(key) + "\"";
    std::size_t cursor = body.find(needle);
    if (cursor == std::string_view::npos) return {};
    cursor += needle.size();
    SkipWhitespace(body, cursor);
    if (cursor >= body.size() || body[cursor] != ':') return {};
    ++cursor;
    SkipWhitespace(body, cursor);
    if (cursor >= body.size() || body[cursor] != '"') return {};

    std::string raw;
    for (++cursor; cursor < body.size(); ++cursor) {
        const char ch = body[cursor];
        if (ch == '"') break;
        if (ch == '\\' && cursor + 1 < body.size()) {
            ++cursor;
            switch (body[cursor]) {
            case 'n': raw.push_back('\n'); break;
            case 'r': raw.push_back('\r'); break;
            case 't': raw.push_back('\t'); break;
            default: raw.push_back(body[cursor]);
            }
            continue;
        }
        raw.push_back(ch);
    }
    return platform::FromUtf8(raw);
}

void Close(std::vector<HINTERNET*>& handles) {
    for (HINTERNET* handle : handles) {
        if (*handle != nullptr) {
            WinHttpCloseHandle(*handle);
            *handle = nullptr;
        }
    }
}

}

bool LicenseClient::Post(platform::Endpoint endpoint, std::string_view body,
                         std::string& response, std::wstring& message) {
    HINTERNET session = nullptr;
    HINTERNET connection = nullptr;
    HINTERNET request = nullptr;
    std::vector<HINTERNET*> handles{&request, &connection, &session};
    auto fail = [&](const wchar_t* text) {
        Close(handles);
        message = text;
        return false;
    };

    session = WinHttpOpen(L"Worship-Launcher/1.1", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                          WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (session == nullptr) return fail(L"WinHTTP could not start.");
    WinHttpSetTimeouts(session, kTimeoutMs, kTimeoutMs, kTimeoutMs, kTimeoutMs);
    DWORD protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
#ifdef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
    protocols |= WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
#endif
    WinHttpSetOption(session, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols));

    connection = WinHttpConnect(session, endpoint.host.c_str(), endpoint.port, 0);
    if (connection == nullptr) return fail(L"Could not reach the license server.");

    const wchar_t* accept[] = {L"application/json", nullptr};
    request = WinHttpOpenRequest(connection, L"POST", endpoint.path.c_str(), nullptr,
                                 WINHTTP_NO_REFERER, accept, 0);
    if (request == nullptr) return fail(L"Could not create the request.");

    const wchar_t* headers = L"Content-Type: application/json\r\n";
    if (!WinHttpSendRequest(request, headers, static_cast<DWORD>(-1L),
                            const_cast<char*>(body.data()), static_cast<DWORD>(body.size()),
                            static_cast<DWORD>(body.size()), 0) ||
        !WinHttpReceiveResponse(request, nullptr)) {
        return fail(L"The server did not respond (check URL, port and firewall).");
    }

    DWORD status = 0;
    DWORD status_size = sizeof(status);
    if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &status_size,
                             WINHTTP_NO_HEADER_INDEX)) {
        return fail(L"Could not read the HTTP status.");
    }

    response.clear();
    std::string chunk;
    while (response.size() < kMaxResponse) {
        DWORD available = 0;
        if (!WinHttpQueryDataAvailable(request, &available) || available == 0) break;
        chunk.resize(available);
        DWORD read = 0;
        if (!WinHttpReadData(request, chunk.data(), available, &read)) break;
        chunk.resize(read);
        response += chunk;
    }
    Close(handles);

    if (status != 200) {
        message = L"The server answered HTTP " + std::to_wstring(status) + L".";
        return false;
    }
    return true;
}

void LicenseClient::Start(platform::Endpoint endpoint, std::wstring key, std::wstring hwid,
                          std::wstring script_id, std::wstring loader) {
    if (busy_.exchange(true)) return;
    if (worker_.joinable()) worker_.join();

    const std::string body = "{\"key\":\"" + platform::JsonEscape(platform::ToUtf8(key)) +
                             "\",\"hwid\":\"" + platform::JsonEscape(platform::ToUtf8(hwid)) +
                             "\",\"script\":\"" +
                             platform::JsonEscape(platform::ToUtf8(script_id)) + "\"}";

    worker_ = std::jthread([this, endpoint = std::move(endpoint), body = std::move(body),
                            loader = std::move(loader)]() {
        auto* outcome = new VerifyOutcome();
        std::string response;
        std::wstring transport_error;
        if (!Post(endpoint, body, response, transport_error)) {
            outcome->message = std::move(transport_error);
        } else {
            switch (FindJsonBool(response, "valid")) {
            case 1:
                outcome->ok = true;
                outcome->message = L"Valid license. Loader copied to the clipboard.";
                outcome->loader = loader;
                break;
            case 0: {
                outcome->message = L"License rejected.";
                if (std::wstring reason = FindJsonString(response, "reason"); !reason.empty()) {
                    outcome->message += L" ";
                    outcome->message += reason;
                }
                break;
            }
            default:
                outcome->message = L"Response without a \"valid\" field.";
            }
        }

        busy_.store(false);
        if (PostMessageW(target_, message_, 0, reinterpret_cast<LPARAM>(outcome)) == FALSE)
            delete outcome;
    });
}

void LicenseClient::Shutdown() {
    if (worker_.joinable()) worker_.join();
    busy_.store(false);
}

}
