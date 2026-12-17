#pragma once

#include "catalog.hpp"
#include "config.hpp"
#include "licensing.hpp"
#include "settings.hpp"
#include "theme.hpp"

#include <memory>
#include <string>
#include <vector>

#include <windows.h>

namespace worship {

enum class Page { Launcher = 0, Scripts, Visuals, Settings, About, Count };

class App {
public:
    App() = default;
    ~App();

    App(const App&) = delete;
    App& operator=(const App&) = delete;

    [[nodiscard]] bool Create(HINSTANCE instance, int show, const Config& config,
                              std::wstring& error);
    [[nodiscard]] HWND Window() const { return window_; }

    static LRESULT CALLBACK Route(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

private:
    LRESULT Handle(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

    void OnCreate(HWND window);
    void OnPaint(HWND window);
    void OnTick();
    void OnClick(int x, int y);
    void OnChar(wchar_t ch);
    void OnVerifyDone(LPARAM lparam);

    void Draw(HDC dc);
    void DrawSidebar(HDC dc);
    void DrawHeader(HDC dc, const wchar_t* eyebrow, const wchar_t* heading, const wchar_t* desc);
    void DrawLauncher(HDC dc);
    void DrawScripts(HDC dc);
    void DrawVisuals(HDC dc);
    void DrawSettings(HDC dc);
    void DrawAbout(HDC dc);
    void DrawToast(HDC dc);

    void Verify();
    void CopyHwid();
    void CopyLoader();
    void SetStatus(std::wstring text, COLORREF color);
    void Toast(std::wstring text);
    void SaveSettings();
    [[nodiscard]] const wchar_t* Tr(const wchar_t* spanish, const wchar_t* english) const;

    HWND window_ = nullptr;
    HINSTANCE instance_ = nullptr;
    theme::Fonts fonts_;
    UINT dpi_ = 96;

    Page page_ = Page::Launcher;
    int hover_nav_ = -1;
    int selected_script_ = 0;
    int tick_ = 0;
    bool dragging_slider_ = false;
    bool editing_key_ = false;
    bool toast_visible_ = false;
    int toast_ticks_ = 0;
    bool verifying_ = false;

    Config config_;
    Settings settings_;
    std::wstring hwid_;
    std::wstring license_key_;
    std::wstring status_{L"Enter your license key and pick a script."};
    COLORREF status_color_ = theme::kMuted;
    std::wstring toast_text_;

    std::unique_ptr<LicenseClient> license_;
    HBRUSH background_brush_ = nullptr;
};

}
