#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <objbase.h>
#include <shellapi.h>

#include <string>

#include "app.hpp"
#include "config.hpp"

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    worship::Config config;
    std::wstring error;
    int argument_count = 0;
    wchar_t** arguments = CommandLineToArgvW(GetCommandLineW(), &argument_count);
    const bool parsed = arguments != nullptr && config.Parse(argument_count, arguments, error);
    if (arguments != nullptr) LocalFree(arguments);

    if (!parsed) {
        MessageBoxW(nullptr, error.c_str(), L"Worship Launcher - arguments", MB_ICONERROR);
        CoUninitialize();
        return 2;
    }
    if (config.ShowHelp()) {
        MessageBoxW(nullptr,
                    L"Usage:\n  WorshipLauncher.exe [/api:URL] [/scripts:URL]\n\n"
                    L"Also: WORSHIP_API and WORSHIP_SCRIPTS.\n"
                    L"Example:\n  WorshipLauncher.exe /api:https://hub.example/api/verify",
                    L"Worship Launcher", MB_ICONINFORMATION);
        CoUninitialize();
        return 0;
    }

    worship::App app;
    if (!app.Create(instance, show, config, error)) {
        MessageBoxW(nullptr, error.c_str(), L"Worship Launcher - startup", MB_ICONERROR);
        CoUninitialize();
        return 1;
    }

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    CoUninitialize();
    return static_cast<int>(message.wParam);
}
