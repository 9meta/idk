#pragma once

#include <string>
#include <string_view>

namespace worship {

struct ScriptItem {
    std::wstring id;
    std::wstring name;
    std::wstring info;
    std::wstring status;
};

inline const ScriptItem kScripts[] = {
    {L"duels_mvs", L"DUELS Murderers VS Sheriffs",
     L"DataModel · ESP, Aim, Auto-Attack & Hitbox", L"READY"},
    {L"future_script_1", L"[Next] Script 2",
     L"Reserved slot for the next hub module", L"SOON"},
};

inline constexpr std::size_t kScriptCount = std::size(kScripts);

inline bool IsReady(std::wstring_view status) { return status == L"READY"; }

inline const ScriptItem* FindScript(std::wstring_view id) {
    for (const auto& script : kScripts)
        if (script.id == id) return &script;
    return nullptr;
}

}
