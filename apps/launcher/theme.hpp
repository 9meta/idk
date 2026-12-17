#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace worship::theme {

constexpr COLORREF kBackground = RGB(11, 11, 14);
constexpr COLORREF kSidebar = RGB(15, 15, 20);
constexpr COLORREF kCard = RGB(22, 22, 29);
constexpr COLORREF kCardRaised = RGB(26, 25, 34);
constexpr COLORREF kBorder = RGB(43, 40, 54);
constexpr COLORREF kText = RGB(239, 237, 246);
constexpr COLORREF kMuted = RGB(133, 128, 148);
constexpr COLORREF kFaint = RGB(100, 95, 112);
constexpr COLORREF kAccent = RGB(151, 104, 235);
constexpr COLORREF kAccentSoft = RGB(190, 151, 255);
constexpr COLORREF kSuccess = RGB(107, 205, 155);
constexpr COLORREF kDanger = RGB(248, 113, 113);
constexpr COLORREF kAccentCard = RGB(42, 30, 62);
constexpr COLORREF kAccentBorder = RGB(87, 61, 126);
constexpr COLORREF kSuccessCard = RGB(31, 43, 38);
constexpr COLORREF kSuccessBorder = RGB(49, 75, 62);

constexpr int kWindowWidth = 1000;
constexpr int kWindowHeight = 650;
constexpr int kSidebarWidth = 218;
constexpr int kNavTop = 132;
constexpr int kNavStep = 49;
constexpr int kNavHeight = 40;

inline RECT Rect(int x, int y, int w, int h) {
    return RECT{x, y, x + w, y + h};
}

inline void FillRect(HDC dc, RECT rc, COLORREF color) {
    const HBRUSH brush = CreateSolidBrush(color);
    ::FillRect(dc, &rc, brush);
    DeleteObject(brush);
}

inline void StrokeRoundRect(HDC dc, RECT rc, COLORREF color, int radius) {
    const HPEN pen = CreatePen(PS_SOLID, 1, color);
    const HGDIOBJ old_pen = SelectObject(dc, pen);
    const HGDIOBJ old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    RoundRect(dc, rc.left, rc.top, rc.right, rc.bottom, radius, radius);
    SelectObject(dc, old_brush);
    SelectObject(dc, old_pen);
    DeleteObject(pen);
}

inline void RoundRectFill(HDC dc, RECT rc, COLORREF fill, COLORREF edge = kBorder,
                          int radius = 10) {
    const HBRUSH brush = CreateSolidBrush(fill);
    const HPEN pen = CreatePen(PS_SOLID, 1, edge);
    const HGDIOBJ old_brush = SelectObject(dc, brush);
    const HGDIOBJ old_pen = SelectObject(dc, pen);
    RoundRect(dc, rc.left, rc.top, rc.right, rc.bottom, radius, radius);
    SelectObject(dc, old_brush);
    SelectObject(dc, old_pen);
    DeleteObject(brush);
    DeleteObject(pen);
}

inline void Dot(HDC dc, int x, int y, int radius, COLORREF color) {
    const HBRUSH brush = CreateSolidBrush(color);
    const HGDIOBJ old = SelectObject(dc, brush);
    Ellipse(dc, x - radius, y - radius, x + radius, y + radius);
    SelectObject(dc, old);
    DeleteObject(brush);
}

inline void DrawTextAt(HDC dc, const wchar_t* text, int x, int y, COLORREF color, HFONT font,
                       UINT flags = DT_LEFT | DT_VCENTER | DT_SINGLELINE) {
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    const HGDIOBJ old = SelectObject(dc, font);
    RECT rc = Rect(x, y, 760, 30);
    DrawTextW(dc, text, -1, &rc, flags | DT_NOPREFIX);
    SelectObject(dc, old);
}

inline void TextInRect(HDC dc, const wchar_t* text, RECT rc, COLORREF color, HFONT font,
                       UINT flags = DT_CENTER | DT_VCENTER | DT_SINGLELINE) {
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    const HGDIOBJ old = SelectObject(dc, font);
    DrawTextW(dc, text, -1, &rc, flags | DT_NOPREFIX);
    SelectObject(dc, old);
}

struct Fonts {
    HFONT brand = nullptr;
    HFONT title = nullptr;
    HFONT body = nullptr;
    HFONT small = nullptr;
    HFONT glyph = nullptr;
    HFONT mono = nullptr;

    void Create(UINT dpi) {
        brand = Make(25, FW_SEMIBOLD, L"Segoe UI", dpi);
        title = Make(25, FW_SEMIBOLD, L"Segoe UI", dpi);
        body = Make(15, FW_MEDIUM, L"Segoe UI", dpi);
        small = Make(12, FW_NORMAL, L"Segoe UI", dpi);
        glyph = Make(20, FW_NORMAL, L"Segoe UI Symbol", dpi);
        mono = Make(13, FW_MEDIUM, L"Consolas", dpi);
    }

    void Destroy() {
        for (HFONT* font : {&brand, &title, &body, &small, &glyph, &mono}) {
            if (*font != nullptr) DeleteObject(*font);
            *font = nullptr;
        }
    }

private:
    static HFONT Make(int points, int weight, const wchar_t* face, UINT dpi) {
        return CreateFontW(-MulDiv(points, static_cast<int>(dpi), 72), 0, 0, 0, weight, FALSE,
                           FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                           CLEARTYPE_QUALITY, VARIABLE_PITCH, face);
    }
};

}
