#include "inspector.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include <windows.h>
#include <commdlg.h>

#include <imgui.h>

namespace vnc::app {
namespace {

constexpr std::size_t kPreviewBytes = 192;

const char* LayoutName(vnc::Layout layout) {
    switch (layout) {
    case vnc::Layout::Auto: return "auto";
    case vnc::Layout::Raw: return "raw";
    case vnc::Layout::Mapped: return "mapped";
    }
    return "?";
}

const char* SectionFlags(const vnc::Section& section) {
    bool readable = (section.characteristics & 0x40000000u) != 0;
    bool writable = (section.characteristics & 0x80000000u) != 0;
    bool executable = (section.characteristics & 0x20000000u) != 0;
    static thread_local char flags[4] = {};
    flags[0] = readable ? 'r' : '-';
    flags[1] = writable ? 'w' : '-';
    flags[2] = executable ? 'x' : '-';
    flags[3] = '\0';
    return flags;
}

}

bool Inspector::Analyze(vnc::IReader& reader, std::string label, std::string& error) {
    error_.clear();
    vnc::PeInfo info;
    if (!vnc::ReadPeInfo(reader, info, layout_, &error)) return false;

    std::string fingerprint;
    if (!vnc::ComputeFingerprint(reader, fingerprint, layout_)) return false;

    info_ = std::move(info);
    fingerprint_ = std::move(fingerprint);
    source_label_ = std::move(label);
    return true;
}

bool Inspector::OpenFile(const std::filesystem::path& path, std::string& error) {
    Reset();
    auto reader = std::make_unique<vnc::FileReader>(vnc::FileReader::FromFile(path));
    if (!reader->IsOpen()) {
        error = "Could not open " + path.string();
        return false;
    }
    file_ = path;
    origin_ = Origin::File;
    if (!Analyze(*reader, path.string(), error)) {
        origin_ = Origin::None;
        return false;
    }
    reader_ = std::move(reader);
    return true;
}

void Inspector::PickFile(void* owner) {
    std::array<wchar_t, 1024> name{};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = static_cast<HWND>(owner);
    dialog.lpstrFilter = L"PE images (*.exe;*.dll;*.sys;*.bin)\0*.exe;*.dll;*.sys;*.bin\0"
                         L"All files (*.*)\0*.*\0";
    dialog.lpstrFile = name.data();
    dialog.nMaxFile = static_cast<DWORD>(name.size());
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&dialog)) return;

    std::string error;
    if (!OpenFile(name.data(), error)) error_ = error;
}

bool Inspector::OpenDriver(std::string& error) {
    if (driver_) return true;
    auto driver = Driver::Open(L"\\\\.\\VncDrv", &error);
    if (!driver) return false;
    driver_ = std::move(*driver);
    return true;
}

bool Inspector::Attach(std::uint32_t pid, std::wstring_view module, std::string& error) {
    if (pid == 0 || module.empty()) {
        error = "PID and module are required";
        return false;
    }
    if (!OpenDriver(error)) return false;

    const auto base = driver_->ModuleBase(pid, module, &error);
    if (!base) return false;

    Reset();
    process_ = std::make_unique<ProcessReader>(*driver_, pid);
    module_view_ = std::make_unique<vnc::ShiftedReader>(*process_, *base);
    reader_ = std::make_unique<vnc::BlockCache>(*module_view_);
    const std::string label = std::to_string(pid) + " · " + std::string(module.begin(), module.end());
    if (!Analyze(*reader_, label, error)) {
        reader_.reset();
        module_view_.reset();
        process_.reset();
        origin_ = Origin::None;
        return false;
    }
    origin_ = Origin::Process;
    pid_ = pid;
    module_ = std::wstring(module);
    return true;
}

bool Inspector::Reload(std::string& error) {
    if (origin_ == Origin::File) {
        return OpenFile(file_, error);
    }
    if (origin_ == Origin::Process) {
        return Attach(pid_, module_, error);
    }
    error = "No source to reload";
    return false;
}

void Inspector::Reset() {
    reader_.reset();
    module_view_.reset();
    process_.reset();
    info_ = {};
    fingerprint_.clear();
    source_label_.clear();
    if (origin_ != Origin::Process) {
        origin_ = Origin::None;
        pid_ = 0;
        module_.clear();
        file_.clear();
    }
}

void Inspector::CopyFingerprint() const {
    if (fingerprint_.empty()) return;
    if (OpenClipboard(nullptr)) {
        EmptyClipboard();
        const std::size_t bytes = (fingerprint_.size() + 1) * sizeof(char);
        if (HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes)) {
            if (void* destination = GlobalLock(memory)) {
                std::memcpy(destination, fingerprint_.c_str(), bytes);
                GlobalUnlock(memory);
                SetClipboardData(CF_TEXT, memory);
            }
        }
        CloseClipboard();
    }
}

void Inspector::Render() {
    ImGui::SetNextWindowPos(ImVec2(20, 20), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(1000, 680), ImGuiCond_FirstUseEver);

    if (!ImGui::Begin("Inspector PE — Worship Hub", nullptr)) {
        ImGui::End();
        return;
    }

    if (ImGui::Button("Open file...")) PickFile(GetActiveWindow());

    ImGui::SameLine();
    if (ImGui::Button(driver_ ? "Driver: connected" : "Connect driver")) {
        std::string error;
        if (!OpenDriver(error)) error_ = error;
    }

    ImGui::SameLine();
    ImGui::SetNextItemWidth(90);
    ImGui::InputText("PID", pid_input_, sizeof(pid_input_), ImGuiInputTextFlags_CharsDecimal);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(230);
    ImGui::InputTextWithHint("Module", "RobloxPlayerBeta.exe", module_input_,
                             sizeof(module_input_));
    ImGui::SameLine();
    if (ImGui::Button("Attach")) {
        std::string error;
        const auto pid = static_cast<std::uint32_t>(std::strtoul(pid_input_, nullptr, 10));
        if (!Attach(pid, std::wstring(module_input_, module_input_ + std::strlen(module_input_)),
                    error))
            error_ = error;
    }

    constexpr const char* kLayouts[] = {"auto", "raw", "mapped"};
    int layout_index = static_cast<int>(layout_);
    ImGui::SetNextItemWidth(120);
    if (ImGui::Combo("Layout", &layout_index, kLayouts, IM_ARRAYSIZE(kLayouts))) {
        layout_ = static_cast<vnc::Layout>(layout_index);
    }

    ImGui::SameLine();
    if (ImGui::Button("Reload") && HasImage()) {
        std::string error;
        if (!Reload(error)) error_ = error;
    }
    ImGui::SameLine();
    if (ImGui::Button("Close source")) Reset();

    if (!error_.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(248, 113, 113, 255));
        ImGui::TextWrapped("%s", error_.c_str());
        ImGui::PopStyleColor();
    }

    ImGui::Separator();

    if (!HasImage()) {
        ImGui::TextDisabled("Open a file or attach to a process and module.");
        ImGui::End();
        return;
    }

    const float left_width = ImGui::GetContentRegionAvail().x * 0.58f;

    if (ImGui::BeginChild("informe", ImVec2(left_width, 0), ImGuiChildFlags_Borders)) {
        ImGui::TextUnformatted(source_label_.c_str());
        ImGui::Text("Layout: %s", LayoutName(layout_));
        ImGui::Separator();

        if (ImGui::BeginTable("secciones", 4,
                              ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg |
                                  ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn("Name");
            ImGui::TableSetupColumn("Address");
            ImGui::TableSetupColumn("Size");
            ImGui::TableSetupColumn("rwx");
            ImGui::TableHeadersRow();

            for (const auto& section : info_.sections) {
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::TextUnformatted(section.name.c_str());
                ImGui::TableSetColumnIndex(1);
                ImGui::Text("0x%08llX", static_cast<unsigned long long>(section.addr));
                ImGui::TableSetColumnIndex(2);
                ImGui::Text("0x%llX", static_cast<unsigned long long>(section.Size()));
                ImGui::TableSetColumnIndex(3);
                ImGui::TextUnformatted(SectionFlags(section));
            }
            ImGui::EndTable();
        }
    }
    ImGui::EndChild();

    ImGui::SameLine();

    if (ImGui::BeginChild("metadatos", ImVec2(0, 0), ImGuiChildFlags_Borders)) {
        ImGui::Text("Machine: 0x%04X", static_cast<unsigned int>(info_.machine));
        ImGui::Text("Secciones: %zu", info_.sections.size());
        ImGui::Text("SizeOfHeaders: 0x%X", static_cast<unsigned int>(info_.size_of_headers));
        ImGui::Text("SizeOfImage: 0x%X", static_cast<unsigned int>(info_.size_of_image));
        ImGui::Text("Timestamp: 0x%08X", static_cast<unsigned int>(info_.timestamp));
        ImGui::Separator();
        ImGui::TextDisabled("SHA-256");
        ImGui::InputTextMultiline("##fingerprint", fingerprint_.data(), fingerprint_.size() + 1,
                                  ImVec2(-FLT_MIN, ImGui::GetTextLineHeight() * 3.f),
                                  ImGuiInputTextFlags_ReadOnly);
        if (ImGui::Button("Copy fingerprint")) CopyFingerprint();

        ImGui::Separator();
        for (const auto& section : info_.sections) {
            ImGui::SeparatorText(section.name.c_str());
            ImGui::Text("RVA 0x%X · %llu bytes", static_cast<unsigned int>(section.rva),
                        static_cast<unsigned long long>(section.Size()));

            std::array<std::uint8_t, kPreviewBytes> bytes{};
            const std::size_t amount = static_cast<std::size_t>(
                std::min<std::uint64_t>(kPreviewBytes, section.Size()));
            if (amount == 0 || !reader_->Read(section.addr, bytes.data(), amount)) continue;

            std::string dump;
            dump.reserve(amount * 3);
            for (std::size_t index = 0; index < amount; ++index) {
                char pair[4] = {};
                std::snprintf(pair, sizeof(pair), "%02X ", bytes[index]);
                dump += pair;
            }
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::TextWrapped("%s", dump.c_str());
            ImGui::PopStyleColor();
            break;
        }
    }
    ImGui::EndChild();

    ImGui::End();
}

}
