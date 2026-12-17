#include "app.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

#include <windowsx.h>

#include "platform.hpp"

namespace worship {
namespace {

constexpr wchar_t kClassName[] = L"WorshipLauncherWindow";
constexpr UINT_PTR kTimerId = 1;
constexpr int kKeyMax = 64;

namespace layout {
constexpr int kSidebar = 218;

int NavItemY(int index) { return theme::kNavTop + index * theme::kNavStep; }

constexpr RECT kHero{248, 132, 968, 260};
constexpr RECT kButtonCopyHwid{812, 293, 948, 333};
constexpr RECT kKeyInput{270, 406, 704, 448};
constexpr RECT kButtonVerify{720, 406, 948, 448};
constexpr int kScriptRowStep = 112;
constexpr RECT kSliderTrack{273, 225, 923, 231};
constexpr RECT kThemeButton{822, 329, 926, 367};
constexpr RECT kLanguageButton{795, 408, 934, 448};
constexpr int kToggleRowStep = 76;
constexpr int kToggleTop = 145;

bool Inside(const RECT& rc, int x, int y) {
    return x >= rc.left && x <= rc.right && y >= rc.top && y <= rc.bottom;
}
}

COLORREF Blend(COLORREF from, COLORREF to, int percent) {
    const int t = std::clamp(percent, 0, 100);
    const auto mix = [t](int a, int b) { return a + (b - a) * t / 100; };
    return RGB(mix(GetRValue(from), GetRValue(to)), mix(GetGValue(from), GetGValue(to)),
               mix(GetBValue(from), GetBValue(to)));
}

bool KeyCharAllowed(wchar_t ch) {
    return (ch >= L'a' && ch <= L'z') || (ch >= L'A' && ch <= L'Z') ||
           (ch >= L'0' && ch <= L'9') || ch == L'-' || ch == L'_';
}

}

App::~App() {
    if (license_) license_->Shutdown();
    fonts_.Destroy();
    if (background_brush_ != nullptr) DeleteObject(background_brush_);
}

bool App::Create(HINSTANCE instance, int show, const Config& config, std::wstring& error) {
    instance_ = instance;
    config_ = config;
    hwid_ = platform::MachineHwid();
    LoadSettings(settings_);

    WNDCLASSEXW window_class{};
    window_class.cbSize = sizeof(window_class);
    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = &App::Route;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    window_class.lpszClassName = kClassName;
    background_brush_ = CreateSolidBrush(theme::kBackground);
    window_class.hbrBackground = background_brush_;
    if (RegisterClassExW(&window_class) == 0) {
        error = L"No se pudo registrar la clase de ventana.";
        return false;
    }

    RECT frame{0, 0, theme::kWindowWidth, theme::kWindowHeight};
    AdjustWindowRect(&frame, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);

    window_ = CreateWindowExW(0, kClassName, L"Worship Launcher",
                              WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                              CW_USEDEFAULT, CW_USEDEFAULT, frame.right - frame.left,
                              frame.bottom - frame.top, nullptr, nullptr, instance, nullptr);
    if (window_ == nullptr) {
        error = L"No se pudo crear la ventana.";
        return false;
    }

    SetLastError(0);
    if (SetWindowLongPtrW(window_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this)) == 0 &&
        GetLastError() != 0) {
        error = L"No se pudo asociar el estado a la ventana.";
        return false;
    }

    OnCreate(window_);
    ShowWindow(window_, show);
    UpdateWindow(window_);
    return true;
}

void App::OnCreate(HWND window) {
    dpi_ = GetDpiForWindow(window);
    if (dpi_ == 0) dpi_ = 96;
    fonts_.Create(dpi_);
    license_ = std::make_unique<LicenseClient>(window, WM_VERIFY_DONE);
    SetTimer(window, kTimerId, 30, nullptr);
}

const wchar_t* App::Tr(const wchar_t* spanish, const wchar_t* english) const {
    return settings_.language == 0 ? spanish : english;
}

void App::SetStatus(std::wstring text, COLORREF color) {
    status_ = std::move(text);
    status_color_ = color;
}

void App::Toast(std::wstring text) {
    toast_text_ = std::move(text);
    toast_visible_ = true;
    toast_ticks_ = 0;
}

void App::SaveSettings() { (void)worship::SaveSettings(settings_, nullptr); }

void App::CopyHwid() {
    if (platform::SetClipboardText(window_, hwid_)) {
        SetStatus(Tr(L"HWID copiado al portapapeles.", L"HWID copied to clipboard."),
                  theme::kSuccess);
        Toast(Tr(L"HWID copiado", L"HWID copied"));
    } else {
        SetStatus(Tr(L"No se pudo usar el portapapeles.", L"Clipboard unavailable."),
                  theme::kDanger);
    }
}

void App::CopyLoader() {
    if (selected_script_ >= static_cast<int>(kScriptCount)) return;
    const auto& script = kScripts[selected_script_];
    const std::wstring loader = L"getgenv().WORSHIP_KEY = \"" + license_key_ +
                                L"\"\nloadstring(game:HttpGet(\"" + config_.LoaderUrl(script.id) +
                                L"\"))()";
    if (platform::SetClipboardText(window_, loader)) {
        SetStatus(Tr(L"Loader copiado al portapapeles.", L"Loader copied to clipboard."),
                  theme::kSuccess);
        Toast(Tr(L"Loader copiado", L"Loader copied"));
    }
}

void App::Verify() {
    if (license_->Busy()) return;
    if (license_key_.empty()) {
        SetStatus(Tr(L"Ingresa una clave de licencia primero.",
                     L"Enter a license key first."),
                  theme::kDanger);
        editing_key_ = true;
        return;
    }
    if (selected_script_ >= static_cast<int>(kScriptCount)) return;
    const auto& script = kScripts[selected_script_];
    if (!IsReady(script.status)) {
        SetStatus(Tr(L"Ese módulo todavía no está disponible.",
                     L"That module is not available yet."),
                  theme::kDanger);
        return;
    }
    if (!config_.Endpoint()) {
        SetStatus(Tr(L"Endpoint de API inválido.", L"Invalid API endpoint."), theme::kDanger);
        return;
    }

    const std::wstring loader =
        L"getgenv().WORSHIP_KEY = \"" + license_key_ +
        L"\"\nloadstring(game:HttpGet(\"" + config_.LoaderUrl(script.id) + L"\"))()";

    verifying_ = true;
    SetStatus(Tr(L"Validando licencia con el servidor…", L"Validating license…"),
              theme::kAccentSoft);
    license_->Start(*config_.Endpoint(), license_key_, hwid_, script.id, loader);
}

void App::OnVerifyDone(LPARAM lparam) {
    auto* outcome = reinterpret_cast<VerifyOutcome*>(lparam);
    verifying_ = false;
    if (outcome == nullptr) return;

    SetStatus(outcome->message, outcome->ok ? theme::kSuccess : theme::kDanger);
    if (outcome->ok) {
        if (platform::SetClipboardText(window_, outcome->loader))
            Toast(Tr(L"Loader copiado", L"Loader copied"));
    }
    delete outcome;
}

void App::OnClick(int x, int y) {
    editing_key_ = false;

    if (x < layout::kSidebar) {
        for (int index = 0; index < static_cast<int>(Page::Count); ++index) {
            const RECT item{15, layout::NavItemY(index), 202,
                            layout::NavItemY(index) + theme::kNavHeight};
            if (layout::Inside(item, x, y)) page_ = static_cast<Page>(index);
        }
        return;
    }

    switch (page_) {
    case Page::Launcher:
        if (layout::Inside(layout::kButtonCopyHwid, x, y)) {
            CopyHwid();
        } else if (layout::Inside(layout::kKeyInput, x, y)) {
            editing_key_ = true;
        } else if (layout::Inside(layout::kButtonVerify, x, y)) {
            Verify();
        }
        break;
    case Page::Scripts:
        for (int index = 0; index < static_cast<int>(kScriptCount); ++index) {
            const RECT row{250, 145 + index * layout::kScriptRowStep, 960,
                           145 + index * layout::kScriptRowStep + 92};
            if (layout::Inside(row, x, y)) {
                selected_script_ = index;
                SetStatus(Tr(L"Módulo seleccionado: ", L"Selected module: ") +
                              kScripts[index].name,
                          theme::kAccentSoft);
            }
        }
        break;
    case Page::Visuals:
        if (y >= 215 && y <= 240) {
            dragging_slider_ = true;
            settings_.intensity = std::clamp((x - 273) * 100 / 650, 0, 100);
            SaveSettings();
        } else if (layout::Inside(layout::kThemeButton, x, y)) {
            settings_.theme = 1 - settings_.theme;
            SaveSettings();
            Toast(Tr(L"Paleta cambiada", L"Theme changed"));
        }
        break;
    case Page::Settings:
        for (int index = 0; index < 3; ++index) {
            const int step = settings_.compact ? 66 : layout::kToggleRowStep;
            const int height = settings_.compact ? 58 : 66;
            const int top = layout::kToggleTop + index * step;
            if (y >= top && y < top + height) {
                bool* flag = index == 0 ? &settings_.compact
                    : index == 1     ? &settings_.quietNotifications
                                     : &settings_.reducedMotion;
                *flag = !*flag;
                SaveSettings();
                Toast(Tr(L"Preferencia guardada", L"Preference saved"));
                break;
            }
        }
        if (layout::Inside(layout::kLanguageButton, x, y)) {
            settings_.language = 1 - settings_.language;
            SaveSettings();
        }
        break;
    case Page::About:
    case Page::Count:
        break;
    }
}

void App::OnChar(wchar_t ch) {
    if (page_ != Page::Launcher || !editing_key_ || license_->Busy()) return;

    if (ch == L'\b') {
        if (!license_key_.empty()) license_key_.pop_back();
    } else if (ch == L'\r' || ch == L'\n') {
        Verify();
    } else if (ch == 27) {
        editing_key_ = false;
    } else if (KeyCharAllowed(ch) && license_key_.size() < kKeyMax) {
        license_key_.push_back(ch);
    }
}

void App::OnTick() {
    ++tick_;
    if (toast_visible_) {
        ++toast_ticks_;
        if (toast_ticks_ > (settings_.quietNotifications ? 40 : 65)) toast_visible_ = false;
    }
}

LRESULT CALLBACK App::Route(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    auto* self = reinterpret_cast<App*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (self != nullptr) return self->Handle(window, message, wparam, lparam);

    if (message == WM_CREATE) return 0;
    return DefWindowProcW(window, message, wparam, lparam);
}

LRESULT App::Handle(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
    case WM_TIMER:
        if (wparam == kTimerId) {
            OnTick();
            InvalidateRect(window, nullptr, FALSE);
        }
        return 0;

    case WM_MOUSEMOVE: {
        const int x = GET_X_LPARAM(lparam);
        const int y = GET_Y_LPARAM(lparam);
        if (dragging_slider_) {
            settings_.intensity = std::clamp((x - 273) * 100 / 650, 0, 100);
            return 0;
        }
        int hover = -1;
        if (x >= 15 && x <= 202) {
            for (int index = 0; index < static_cast<int>(Page::Count); ++index) {
                const int top = layout::NavItemY(index);
                if (y >= top && y < top + theme::kNavHeight) hover = index;
            }
        }
        hover_nav_ = hover;
        TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, window, 0};
        TrackMouseEvent(&track);
        return 0;
    }

    case WM_MOUSELEAVE:
        hover_nav_ = -1;
        dragging_slider_ = false;
        return 0;

    case WM_LBUTTONDOWN:
        SetCapture(window);
        OnClick(GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
        InvalidateRect(window, nullptr, FALSE);
        return 0;

    case WM_LBUTTONUP:
        if (dragging_slider_) SaveSettings();
        dragging_slider_ = false;
        ReleaseCapture();
        return 0;

    case WM_CHAR:
        OnChar(static_cast<wchar_t>(wparam));
        InvalidateRect(window, nullptr, FALSE);
        return 0;

    case WM_KEYDOWN:
        if (editing_key_ && (GetKeyState(VK_CONTROL) & 0x8000) != 0 &&
            (wparam == 'V' || wparam == 'v')) {
            const std::wstring pasted = platform::ClipboardText(window);
            license_key_.clear();
            for (const wchar_t ch : pasted) {
                if (KeyCharAllowed(ch) && license_key_.size() < kKeyMax) license_key_.push_back(ch);
            }
            InvalidateRect(window, nullptr, FALSE);
            return 0;
        }
        if (wparam == VK_ESCAPE) editing_key_ = false;
        return 0;

    case WM_VERIFY_DONE:
        OnVerifyDone(lparam);
        InvalidateRect(window, nullptr, FALSE);
        return 0;

    case WM_ERASEBKGND: {
        RECT client{};
        GetClientRect(window, &client);
        FillRect(reinterpret_cast<HDC>(wparam), &client, background_brush_);
        return 1;
    }

    case WM_PAINT:
        OnPaint(window);
        return 0;

    case WM_DESTROY:
        KillTimer(window, kTimerId);
        if (license_) license_->Shutdown();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}

void App::OnPaint(HWND window) {
    PAINTSTRUCT paint{};
    const HDC dc = BeginPaint(window, &paint);
    RECT client{};
    GetClientRect(window, &client);
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;

    const HDC memory = CreateCompatibleDC(dc);
    const HBITMAP bitmap = CreateCompatibleBitmap(dc, width, height);
    const HGDIOBJ old = SelectObject(memory, bitmap);

    Draw(memory);

    BitBlt(dc, 0, 0, width, height, memory, 0, 0, SRCCOPY);
    SelectObject(memory, old);
    DeleteObject(bitmap);
    DeleteDC(memory);
    EndPaint(window, &paint);
}

void App::Draw(HDC dc) {
    theme::FillRect(dc, RECT{0, 0, theme::kWindowWidth, theme::kWindowHeight},
                    theme::kBackground);
    DrawSidebar(dc);

    switch (page_) {
    case Page::Launcher: DrawLauncher(dc); break;
    case Page::Scripts: DrawScripts(dc); break;
    case Page::Visuals: DrawVisuals(dc); break;
    case Page::Settings: DrawSettings(dc); break;
    case Page::About:
    case Page::Count: DrawAbout(dc); break;
    }

    DrawToast(dc);
}

void App::DrawSidebar(HDC dc) {
    theme::FillRect(dc, RECT{0, 0, theme::kSidebar, theme::kWindowHeight}, theme::kSidebar);
    theme::FillRect(dc, RECT{theme::kSidebar - 1, 0, theme::kSidebar, theme::kWindowHeight},
                    theme::kBorder);

    const RECT logo{24, 24, 62, 62};
    theme::RoundRectFill(dc, logo, theme::kAccentCard, theme::kAccentBorder, 11);
    theme::TextInRect(dc, L"W", logo, theme::kAccentSoft, fonts_.brand);
    theme::DrawTextAt(dc, L"WORSHIP", 72, 22, theme::kText, fonts_.brand);
    theme::DrawTextAt(dc, L"LAUNCHER", 72, 45, theme::kMuted, fonts_.small);

    theme::DrawTextAt(dc, Tr(L"ESPACIO", L"WORKSPACE"), 25, 108, theme::kFaint, fonts_.small);

    static const wchar_t* const kGlyphs[] = {L"◈", L"▤", L"◉", L"⚙", L"ⓘ"};
    static const wchar_t* const kNamesEs[] = {L"Launcher", L"Scripts", L"Visuales", L"Opciones",
                                              L"Acerca de"};
    static const wchar_t* const kNamesEn[] = {L"Launcher", L"Scripts", L"Visuals", L"Settings",
                                              L"About"};
    for (int index = 0; index < static_cast<int>(Page::Count); ++index) {
        const int y = layout::NavItemY(index);
        const RECT item{15, y, 202, y + theme::kNavHeight};
        const bool active = page_ == static_cast<Page>(index);
        if (active) {
            theme::RoundRectFill(dc, item, theme::kAccentCard, theme::kBorder, 8);
            theme::FillRect(dc, RECT{15, y + 9, 18, y + 31}, theme::kAccent);
        } else if (hover_nav_ == index) {
            theme::RoundRectFill(dc, item, theme::kCard, theme::kBorder, 8);
        }
        theme::DrawTextAt(dc, kGlyphs[index], 29, y + 1,
                          active ? theme::kAccentSoft : theme::kMuted, fonts_.glyph);
        theme::DrawTextAt(dc, settings_.language == 0 ? kNamesEs[index] : kNamesEn[index], 61,
                          y + 1, active ? theme::kText : theme::kMuted, fonts_.body);
    }

    theme::FillRect(dc, RECT{24, 568, 194, 569}, theme::kBorder);
    theme::Dot(dc, 34, 605, 4, theme::kSuccess);
    theme::DrawTextAt(dc, Tr(L"HWID bloqueado", L"HWID locked"), 47, 592, theme::kMuted,
                      fonts_.small);
    theme::DrawTextAt(dc, hwid_.c_str(), 25, 622, theme::kFaint, fonts_.mono);
}

void App::DrawHeader(HDC dc, const wchar_t* eyebrow, const wchar_t* heading,
                     const wchar_t* desc) {
    theme::DrawTextAt(dc, eyebrow, 250, 28, theme::kAccentSoft, fonts_.small);
    theme::DrawTextAt(dc, heading, 250, 51, theme::kText, fonts_.title);
    theme::DrawTextAt(dc, desc, 250, 83, theme::kMuted, fonts_.small);
    theme::Dot(dc, 889, 42, 4, theme::kSuccess);
    theme::DrawTextAt(dc, L"READY", 901, 29, theme::kMuted, fonts_.small);
    theme::FillRect(dc, RECT{248, 112, 968, 113}, theme::kBorder);
}

void App::DrawLauncher(HDC dc) {
    DrawHeader(dc, Tr(L"LICENCIA Y LOADER  /  01", L"LICENSE & LOADER  /  01"),
               Tr(L"Worship Launcher", L"Worship Launcher"),
               Tr(L"Valida tu licencia ligada al HWID y copia el loader del módulo.",
                  L"Validate your HWID-locked license and copy the module loader."));

    theme::RoundRectFill(dc, layout::kHero, RGB(19, 17, 26), RGB(58, 45, 78), 13);
    const float phase = settings_.reducedMotion ? 0.0f
                                                : static_cast<float>(tick_ % 240) / 240.0f *
                                                      6.2831853f;
    const int float_y = static_cast<int>(std::sin(phase) * 4.0f);
    for (int ring = 0; ring < 4; ++ring) {
        const RECT glow{540 - ring * 14, 152 - ring * 7, 676 + ring * 28, 236 + ring * 14};
        theme::StrokeRoundRect(dc, glow,
                               RGB(34 + ring * 3, 25 + ring * 2, 48 + ring * 4), 13);
    }
    theme::DrawTextAt(dc, L"WORSHIP HUB", 274, 156 + float_y, theme::kText, fonts_.brand);
    theme::DrawTextAt(dc, Tr(L"Acceso a scripts bloqueado por hardware",
                             L"Hardware-locked script access"),
                      274, 188 + float_y, RGB(167, 157, 184), fonts_.small);
    const int accent_width = 40 + settings_.intensity * 96 / 100;
    theme::FillRect(dc, RECT{274, 224, 274 + accent_width, 226},
                    Blend(theme::kBorder, theme::kAccent, settings_.intensity));

    theme::RoundRectFill(dc, RECT{248, 276, 968, 350}, theme::kCard);
    theme::DrawTextAt(dc, Tr(L"IDENTIFICADOR DEL DISPOSITIVO", L"DEVICE IDENTIFIER"), 270, 288,
                      theme::kAccentSoft, fonts_.small);
    theme::DrawTextAt(dc, hwid_.c_str(), 270, 312, theme::kText, fonts_.mono);
    theme::RoundRectFill(dc, layout::kButtonCopyHwid, theme::kCardRaised, theme::kBorder, 8);
    theme::TextInRect(dc, Tr(L"Copiar HWID", L"Copy HWID"), layout::kButtonCopyHwid,
                      theme::kText, fonts_.small);

    theme::RoundRectFill(dc, RECT{248, 366, 968, 544}, theme::kCard);
    theme::DrawTextAt(dc, Tr(L"CLAVE DE LICENCIA", L"LICENSE KEY"), 270, 380,
                      theme::kAccentSoft, fonts_.small);

    theme::RoundRectFill(dc, layout::kKeyInput, theme::kCardRaised,
                         editing_key_ ? theme::kAccent : theme::kBorder, 8);
    const bool show_caret = editing_key_ && (tick_ / 16) % 2 == 0;
    if (license_key_.empty()) {
        theme::DrawTextAt(dc, Tr(L"Haz clic aquí para escribir o pegar tu clave…",
                                 L"Click here to type or paste your key…"),
                          284, 412, theme::kMuted, fonts_.mono);
    } else {
        std::wstring shown = license_key_;
        if (show_caret) shown.push_back(L'|');
        theme::DrawTextAt(dc, shown.c_str(), 284, 412, theme::kText, fonts_.mono);
    }

    const bool busy = license_->Busy();
    theme::RoundRectFill(dc, layout::kButtonVerify, busy ? theme::kCardRaised : theme::kAccent,
                         theme::kAccentSoft, 8);
    theme::TextInRect(dc, busy ? Tr(L"Validando…", L"Validating…")
                               : Tr(L"Validar y copiar loader", L"Validate & copy loader"),
                      layout::kButtonVerify, busy ? theme::kMuted : theme::kBackground,
                      fonts_.small);

    const ScriptItem& script = kScripts[selected_script_];
    theme::DrawTextAt(dc, (Tr(L"Módulo: ", L"Module: ") + script.name + L"  ·  " + script.info)
                              .c_str(),
                      270, 464, theme::kMuted, fonts_.small);
    theme::DrawTextAt(dc, status_.c_str(), 270, 498, status_color_, fonts_.body);

    theme::RoundRectFill(dc, RECT{248, 552, 480, 618}, theme::kCard);
    theme::RoundRectFill(dc, RECT{492, 552, 724, 618}, theme::kCard);
    theme::RoundRectFill(dc, RECT{736, 552, 968, 618}, theme::kCard);
    theme::DrawTextAt(dc, L"01 · AUTH", 266, 560, theme::kAccentSoft, fonts_.small);
    theme::DrawTextAt(dc, L"POST /api/verify", 266, 586, theme::kText, fonts_.small);
    theme::DrawTextAt(dc, L"02 · MÓDULO", 510, 560, theme::kAccentSoft, fonts_.small);
    theme::DrawTextAt(dc, script.id.c_str(), 510, 586, theme::kText, fonts_.small);
    theme::DrawTextAt(dc, L"03 · PORTAPAPELES", 754, 560, theme::kAccentSoft, fonts_.small);
    theme::DrawTextAt(dc, L"Loader Luau listo", 754, 586, theme::kText, fonts_.small);

    const std::string endpoint =
        config_.Endpoint() ? platform::ToUtf8(config_.ApiSource()) : std::string("-");
    theme::DrawTextAt(dc, (L"API: " + platform::FromUtf8(endpoint)).c_str(), 250, 626,
                      theme::kFaint, fonts_.small);
}

void App::DrawScripts(HDC dc) {
    DrawHeader(dc, Tr(L"MÓDULOS  /  02", L"MODULES  /  02"), Tr(L"Scripts", L"Scripts"),
               Tr(L"Selecciona el módulo que quieres validar y copiar.",
                  L"Pick the module you want to validate and copy."));

    for (int index = 0; index < static_cast<int>(kScriptCount); ++index) {
        const auto& script = kScripts[index];
        const int y = 145 + index * layout::kScriptRowStep;
        const bool selected = selected_script_ == index;
        theme::RoundRectFill(dc, RECT{250, y, 960, y + 92}, theme::kCard,
                             selected ? theme::kAccent : theme::kBorder, 10);

        const RECT icon{268, y + 25, 310, y + 67};
        theme::RoundRectFill(dc, icon, RGB(39, 29, 55), RGB(73, 52, 103), 9);
        theme::TextInRect(dc, L"✦", icon, theme::kAccentSoft, fonts_.glyph);

        theme::DrawTextAt(dc, script.name.c_str(), 326, y + 16, theme::kText, fonts_.body);
        theme::DrawTextAt(dc, script.info.c_str(), 326, y + 48, theme::kMuted, fonts_.small);

        const bool ready = IsReady(script.status);
        const RECT tag{825, y + 31, 935, y + 61};
        theme::RoundRectFill(dc, tag, ready ? theme::kSuccessCard : theme::kCardRaised,
                             ready ? theme::kSuccessBorder : theme::kBorder, 7);
        theme::TextInRect(dc, selected ? L"SELECTED" : script.status.c_str(), tag,
                          ready ? theme::kSuccess : theme::kMuted, fonts_.small);
    }
}

void App::DrawVisuals(HDC dc) {
    DrawHeader(dc, Tr(L"APARIENCIA  /  03", L"APPEARANCE  /  03"),
               Tr(L"Visuales", L"Visuals"),
               Tr(L"Ajustes visuales del launcher.", L"Launcher visual preferences."));

    theme::RoundRectFill(dc, RECT{250, 140, 960, 282}, theme::kCard);
    theme::DrawTextAt(dc, Tr(L"Intensidad de la interfaz", L"Interface intensity"), 272, 158,
                      theme::kText, fonts_.body);
    theme::DrawTextAt(dc, Tr(L"Ajusta la presencia del color de acento",
                             L"Adjust how much accent the UI shows"),
                      272, 185, theme::kMuted, fonts_.small);
    const std::wstring percent = std::to_wstring(settings_.intensity) + L"%";
    theme::DrawTextAt(dc, percent.c_str(), 884, 157, theme::kAccentSoft, fonts_.mono);
    theme::RoundRectFill(dc, layout::kSliderTrack, RGB(47, 43, 56), RGB(47, 43, 56), 6);
    theme::RoundRectFill(dc, RECT{273, 225, 273 + 650 * settings_.intensity / 100, 231},
                         theme::kAccent, theme::kAccent, 6);
    theme::Dot(dc, 273 + 650 * settings_.intensity / 100, 228, 8, theme::kAccentSoft);

    theme::RoundRectFill(dc, RECT{250, 302, 960, 414}, theme::kCard);
    theme::DrawTextAt(dc, Tr(L"Tema de acento", L"Accent theme"), 272, 320, theme::kText,
                      fonts_.body);
    theme::DrawTextAt(dc, Tr(L"Paleta actual", L"Current palette"), 272, 348, theme::kMuted,
                      fonts_.small);
    theme::RoundRectFill(dc, layout::kThemeButton, RGB(41, 30, 58), RGB(92, 65, 132), 8);
    theme::Dot(dc, 841, 348, 5, theme::kAccentSoft);
    theme::DrawTextAt(dc, settings_.theme == 0 ? L"Violeta" : L"Bosque", 854, 334, theme::kText,
                      fonts_.small);
}

void App::DrawSettings(HDC dc) {
    DrawHeader(dc, Tr(L"PREFERENCIAS  /  04", L"PREFERENCES  /  04"),
               Tr(L"Opciones", L"Settings"),
               Tr(L"Preferencias generales de la aplicación.",
                  L"General application preferences."));

    const wchar_t* titles[3] = {Tr(L"Diseño compacto", L"Compact layout"),
                                Tr(L"Avisos discretos", L"Quiet notifications"),
                                Tr(L"Movimiento reducido", L"Reduced motion")};
    const wchar_t* descriptions[3] = {
        Tr(L"Reduce el espacio entre elementos", L"Reduce spacing between elements"),
        Tr(L"Los avisos desaparecen antes", L"Toasts disappear sooner"),
        Tr(L"Menos animaciones y transiciones", L"Less motion in transitions")};
    const bool values[3] = {settings_.compact, settings_.quietNotifications,
                            settings_.reducedMotion};

    for (int index = 0; index < 3; ++index) {
        const int step = settings_.compact ? 66 : layout::kToggleRowStep;
        const int height = settings_.compact ? 58 : 66;
        const int y = layout::kToggleTop + index * step;
        theme::RoundRectFill(dc, RECT{250, y, 960, y + height}, theme::kCard);
        theme::DrawTextAt(dc, titles[index], 270, y + 7, theme::kText, fonts_.body);
        theme::DrawTextAt(dc, descriptions[index], 270, y + 31, theme::kMuted, fonts_.small);

        const RECT track{910, y + 21, 952, y + 44};
        theme::RoundRectFill(dc, track, values[index] ? RGB(74, 48, 112) : RGB(43, 41, 49),
                             values[index] ? theme::kAccent : theme::kBorder, 22);
        theme::Dot(dc, values[index] ? 940 : 922, y + 32, 8,
                   values[index] ? theme::kAccentSoft : RGB(150, 146, 158));
    }

    theme::RoundRectFill(dc, RECT{250, 388, 960, 476}, theme::kCard);
    theme::DrawTextAt(dc, Tr(L"Idioma", L"Language"), 270, 402, theme::kText, fonts_.body);
    theme::DrawTextAt(dc, Tr(L"Elige el idioma de la interfaz", L"Choose the UI language"),
                      270, 429, theme::kMuted, fonts_.small);
    theme::RoundRectFill(dc, layout::kLanguageButton, theme::kCardRaised, theme::kBorder, 8);
    theme::DrawTextAt(dc, settings_.language == 0 ? L"Español  ▾" : L"English  ▾", 811, 414,
                      theme::kText, fonts_.small);
}

void App::DrawAbout(HDC dc) {
    DrawHeader(dc, Tr(L"INFORMACIÓN  /  05", L"INFORMATION  /  05"),
               Tr(L"Acerca de Worship Hub", L"About Worship Hub"),
               Tr(L"Launcher Win32 con verificación de licencia por HWID.",
                  L"Win32 launcher with HWID license verification."));

    theme::RoundRectFill(dc, RECT{250, 145, 960, 374}, theme::kCard);
    theme::RoundRectFill(dc, RECT{280, 183, 334, 237}, theme::kAccentCard, theme::kAccentBorder,
                         14);
    theme::TextInRect(dc, L"W", RECT{280, 183, 334, 237}, theme::kAccentSoft, fonts_.brand);
    theme::DrawTextAt(dc, L"Worship Launcher", 356, 180, theme::kText, fonts_.title);
    theme::DrawTextAt(dc, Tr(L"Win32 · WinHTTP · Licencias por HWID",
                             L"Win32 · WinHTTP · HWID licensing"),
                      356, 214, theme::kMuted, fonts_.small);

    theme::DrawTextAt(dc, L"HWID", 280, 292, theme::kMuted, fonts_.small);
    theme::DrawTextAt(dc, hwid_.c_str(), 356, 288, theme::kText, fonts_.mono);
    theme::DrawTextAt(dc, L"BUILD", 280, 324, theme::kMuted, fonts_.small);
    theme::DrawTextAt(dc, L"RELEASE  /  WIN32", 356, 320, theme::kText, fonts_.mono);

    theme::DrawTextAt(dc, L"API", 280, 350, theme::kMuted, fonts_.small);
    theme::DrawTextAt(dc, config_.ApiSource().c_str(), 356, 346, theme::kText, fonts_.mono);

    theme::TextInRect(dc,
                      Tr(L"El loader copiado define WORSHIP_KEY y descarga el módulo desde tu "
                         L"servidor. Nada se escribe en disco.",
                         L"The copied loader sets WORSHIP_KEY and fetches the module from your "
                         L"server. Nothing is written to disk."),
                      RECT{250, 382, 960, 460}, theme::kMuted, fonts_.small,
                      DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
}

void App::DrawToast(HDC dc) {
    if (!toast_visible_) return;
    const RECT box{700, 568, 958, 616};
    theme::RoundRectFill(dc, box, RGB(31, 27, 40), RGB(83, 62, 111), 9);
    theme::Dot(dc, 720, 592, 4, theme::kSuccess);
    theme::DrawTextAt(dc, toast_text_.c_str(), 735, 577, theme::kText, fonts_.small);
}

}
