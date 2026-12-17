#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <dcomp.h>
#include <wrl/client.h>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using Microsoft::WRL::ComPtr;

struct Vec2 { float x, y; };
struct Vec3 { float x, y, z; };
struct Vec4 { float x, y, z, w; };
struct Mat4 { float m[16]; };

static Vec3 Sub(Vec3 a, Vec3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
static float Dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static Vec3 Cross(Vec3 a, Vec3 b) {
    return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}
static Vec3 Norm(Vec3 a) {
    const float l = std::sqrt(Dot(a, a));
    if (l < 1e-6f) return { 0.f, 0.f, 0.f };
    return { a.x / l, a.y / l, a.z / l };
}

static Vec4 Mul(const Mat4& a, const Vec4& v) {
    return {
        v.x * a.m[0] + v.y * a.m[4] + v.z * a.m[8]  + a.m[12],
        v.x * a.m[1] + v.y * a.m[5] + v.z * a.m[9]  + a.m[13],
        v.x * a.m[2] + v.y * a.m[6] + v.z * a.m[10] + a.m[14],
        v.x * a.m[3] + v.y * a.m[7] + v.z * a.m[11] + a.m[15],
    };
}

static Mat4 MulM(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            float s = 0.f;
            for (int k = 0; k < 4; k++) s += a.m[i + 4 * k] * b.m[k + 4 * j];
            r.m[i + 4 * j] = s;
        }
    }
    return r;
}

static Mat4 Perspective(float fovY, float aspect, float zn, float zf) {
    const float f = 1.f / std::tan(fovY * 0.5f);
    Mat4 r{};
    r.m[0] = f / aspect;
    r.m[5] = f;
    r.m[10] = zf / (zn - zf);
    r.m[11] = -1.f;
    r.m[14] = (zn * zf) / (zn - zf);
    return r;
}

static Mat4 LookAt(Vec3 eye, Vec3 at, Vec3 up) {
    Vec3 f = Norm(Sub(at, eye));
    Vec3 s = Norm(Cross(f, up));
    Vec3 u = Cross(s, f);
    Mat4 r{};
    r.m[0] = s.x; r.m[4] = s.y; r.m[8]  = s.z;
    r.m[1] = u.x; r.m[5] = u.y; r.m[9]  = u.z;
    r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
    r.m[12] = -Dot(s, eye);
    r.m[13] = -Dot(u, eye);
    r.m[14] = Dot(f, eye);
    r.m[15] = 1.f;
    return r;
}

static bool W2S(const Mat4& vm, Vec3 w, Vec2 vp, Vec2& out) {
    Vec4 c = Mul(vm, { w.x, w.y, w.z, 1.f });
    if (c.w < 0.01f) return false;
    const float nx = c.x / c.w;
    const float ny = c.y / c.w;
    if (nx < -1.2f || nx > 1.2f || ny < -1.2f || ny > 1.2f) return false;
    out = { (nx * 0.5f + 0.5f) * vp.x, (0.5f - ny * 0.5f) * vp.y };
    return true;
}

struct Target { Vec3 pos; float ang, radius, height; std::string label; };

struct Scene {
    Mat4 vm{};
    Vec2 vp{ 800, 600 };
    std::vector<Target> targets;
    float t = 0.f;

    Scene() {
        for (int i = 0; i < 3; i++) {
            targets.push_back({ {}, i * 2.094f, 8.f + i * 4.f, -1.f + i * 1.2f,
                                "Player" + std::to_string(i + 1) });
        }
    }

    void Update(float dt, Vec2 viewport) {
        vp = viewport;
        t += dt;
        for (auto& tg : targets) {
            const float a = tg.ang + t * 0.6f;
            tg.pos = { std::sin(a) * tg.radius, tg.height, -14.f - std::cos(a) * 3.f };
        }
        vm = MulM(Perspective(1.15f, vp.x / vp.y, 0.1f, 500.f),
                  LookAt({ 0, 0, 0 }, { 0, 0, -1 }, { 0, 1, 0 }));
    }
};

static int g_fail = 0;
static void SelfTest(Vec2 vp) {
    Mat4 vm = MulM(Perspective(1.2f, vp.x / vp.y, 0.1f, 500.f),
                   LookAt({ 0, 0, 0 }, { 0, 0, -1 }, { 0, 1, 0 }));
    Vec2 s;
    const bool center = W2S(vm, { 0, 0, -10 }, vp, s)
        && std::abs(s.x - vp.x * 0.5f) < 0.5f && std::abs(s.y - vp.y * 0.5f) < 0.5f;
    const bool behind = !W2S(vm, { 0, 0, 10 }, vp, s);
    const bool right  = W2S(vm, { 5, 0, -10 }, vp, s) && s.x > vp.x * 0.5f;
    const bool up     = W2S(vm, { 0, 5, -10 }, vp, s) && s.y < vp.y * 0.5f;
    char b[160];
    std::snprintf(b, sizeof(b), "selftest center=%d behind=%d right=%d up=%d\n",
              center, behind, right, up);
    OutputDebugStringA(b);
    g_fail = !(center && behind && right && up);
}

class Overlay {
    HWND hwnd_ = nullptr;
    ComPtr<ID3D11Device> dev_;
    ComPtr<ID3D11DeviceContext> ctx_;
    ComPtr<IDXGISwapChain1> sc_;
    ComPtr<IDCompositionDevice> dcDev_;
    ComPtr<IDCompositionTarget> dcTarget_;
    ComPtr<IDCompositionVisual> dcVisual_;
    ComPtr<ID3D11RenderTargetView> rtv_;
    bool imguiWin32Init_ = false;
    bool imguiDx11Init_ = false;
    bool imguiCtxCreated_ = false;
    int w_ = 0, h_ = 0;

    bool MakeRtv() {
        rtv_.Reset();
        ComPtr<ID3D11Texture2D> bb;
        if (FAILED(sc_->GetBuffer(0, IID_PPV_ARGS(&bb)))) return false;
        return SUCCEEDED(dev_->CreateRenderTargetView(bb.Get(), nullptr, &rtv_));
    }

public:
    static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
        if (m == WM_NCHITTEST) return HTTRANSPARENT;
        if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
        return DefWindowProcW(h, m, w, l);
    }

    bool Init() {
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = WndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = L"VncOverlay";
        RegisterClassExW(&wc);

        hwnd_ = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE |
            WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP,
            L"VncOverlay", L"", WS_POPUP, 0, 0, 800, 600,
            nullptr, nullptr, wc.hInstance, nullptr);
        if (!hwnd_) {
            Shutdown();
            return false;
        }

        ComPtr<IDXGIDevice> dxgi;
        if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
                D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION,
                &dev_, nullptr, &ctx_))) {
            Shutdown();
            return false;
        }
        if (FAILED(dev_.As(&dxgi))) {
            Shutdown();
            return false;
        }

        ComPtr<IDXGIAdapter> ad;
        if (FAILED(dxgi->GetAdapter(&ad))) {
            Shutdown();
            return false;
        }
        ComPtr<IDXGIFactory2> fac;
        if (FAILED(ad->GetParent(IID_PPV_ARGS(&fac)))) {
            Shutdown();
            return false;
        }

        DXGI_SWAP_CHAIN_DESC1 d{};
        d.Width = 800; d.Height = 600; d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        d.SampleDesc.Count = 1; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        d.BufferCount = 2; d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        d.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED; d.Scaling = DXGI_SCALING_STRETCH;
        if (FAILED(fac->CreateSwapChainForComposition(dev_.Get(), &d, nullptr, &sc_))) {
            Shutdown();
            return false;
        }

        if (FAILED(DCompositionCreateDevice(dxgi.Get(), IID_PPV_ARGS(&dcDev_))) ||
            FAILED(dcDev_->CreateTargetForHwnd(hwnd_, TRUE, &dcTarget_)) ||
            FAILED(dcDev_->CreateVisual(&dcVisual_)) ||
            FAILED(dcVisual_->SetContent(sc_.Get())) ||
            FAILED(dcTarget_->SetRoot(dcVisual_.Get())) ||
            FAILED(dcDev_->Commit())) {
            Shutdown();
            return false;
        }

        w_ = 800; h_ = 600;
        if (!MakeRtv()) {
            Shutdown();
            return false;
        }

        if (!ImGui::CreateContext()) {
            Shutdown();
            return false;
        }
        imguiCtxCreated_ = true;

        ImGui::GetIO().IniFilename = nullptr;
        ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;

        if (!ImGui_ImplWin32_Init(hwnd_)) {
            Shutdown();
            return false;
        }
        imguiWin32Init_ = true;

        if (!ImGui_ImplDX11_Init(dev_.Get(), ctx_.Get())) {
            Shutdown();
            return false;
        }
        imguiDx11Init_ = true;

        ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
        return true;
    }

    void Resize(int w, int h) {
        if (!w || !h || (w == w_ && h == h_)) return;
        rtv_.Reset();
        if (FAILED(sc_->ResizeBuffers(0, static_cast<UINT>(w), static_cast<UINT>(h), DXGI_FORMAT_UNKNOWN, 0))) {
            return;
        }
        w_ = w; h_ = h;
        if (!MakeRtv()) rtv_.Reset();
    }

    void Sync(HWND target) {
        if (!target || GetAncestor(GetForegroundWindow(), GA_ROOT) != target) {
            ShowWindow(hwnd_, SW_HIDE);
            return;
        }
        RECT rc;
        POINT tl{ 0, 0 };
        GetClientRect(target, &rc);
        ClientToScreen(target, &tl);
        const int w = rc.right - rc.left;
        const int h = rc.bottom - rc.top;
        if (w <= 0 || h <= 0) return;
        Resize(w, h);
        SetWindowPos(hwnd_, HWND_TOPMOST, tl.x, tl.y, w, h,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }

    void Frame(const Scene& scene) {
        if (!rtv_) return;

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        auto* dl = ImGui::GetBackgroundDrawList();
        for (auto& t : scene.targets) {
            Vec2 s;
            if (!W2S(scene.vm, t.pos, scene.vp, s)) continue;
            dl->AddRect({ s.x - 22, s.y - 58 }, { s.x + 22, s.y + 8 },
                        IM_COL32(60, 200, 255, 220), 3.f, 0, 1.5f);
            dl->AddText({ s.x - 22, s.y - 74 }, IM_COL32_WHITE, t.label.c_str());
            dl->AddText({ s.x - 22, s.y + 12 }, IM_COL32(160, 255, 160, 255), "100");
        }
        if (g_fail) {
            dl->AddText({ 12, 12 }, IM_COL32(255, 80, 80, 255), "SELFTEST FAIL");
        } else {
            char b[64];
            std::snprintf(b, sizeof(b), "fps %.0f", static_cast<double>(ImGui::GetIO().Framerate));
            dl->AddText({ 12, 12 }, IM_COL32(120, 255, 120, 255), b);
        }

        ImGui::Render();
        const float clear[4] = { 0, 0, 0, 0 };
        ctx_->OMSetRenderTargets(1, rtv_.GetAddressOf(), nullptr);
        ctx_->ClearRenderTargetView(rtv_.Get(), clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        sc_->Present(1, 0);
    }

    void Shutdown() {
        if (imguiDx11Init_) {
            ImGui_ImplDX11_Shutdown();
            imguiDx11Init_ = false;
        }
        if (imguiWin32Init_) {
            ImGui_ImplWin32_Shutdown();
            imguiWin32Init_ = false;
        }
        if (imguiCtxCreated_) {
            ImGui::DestroyContext();
            imguiCtxCreated_ = false;
        }
        rtv_.Reset();
        dcVisual_.Reset();
        dcTarget_.Reset();
        dcDev_.Reset();
        sc_.Reset();
        ctx_.Reset();
        dev_.Reset();
        if (hwnd_) {
            DestroyWindow(hwnd_);
            hwnd_ = nullptr;
        }
    }

    HWND Hwnd() const { return hwnd_; }
    int Width() const { return w_; }
    int Height() const { return h_; }
};

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    Overlay ov;
    if (!ov.Init()) return 1;

    Scene scene;
    bool run = true, tested = false, quit = false;

    while (!quit) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                quit = true;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (quit) break;
        if (GetAsyncKeyState(VK_INSERT) & 1) run = !run;
        if (GetAsyncKeyState(VK_END) & 1) break;
        if (!run) { Sleep(16); continue; }

        HWND rb = FindWindowW(L"Roblox", nullptr);
        ov.Sync(rb);
        if (!IsWindowVisible(ov.Hwnd())) { Sleep(16); continue; }

        const Vec2 vp{ static_cast<float>(ov.Width()), static_cast<float>(ov.Height()) };
        scene.Update(1.f / 60.f, vp);
        if (!tested) { SelfTest(vp); tested = true; }

        ov.Frame(scene);
    }
    ov.Shutdown();
    return 0;
}
