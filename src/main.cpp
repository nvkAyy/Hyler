#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <string>
#include <vector>
#include "ui/MainWindow.hpp"

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR pCmdLine, int nCmdShow) {
    // Single Instance Lock
    HANDLE hMutex = CreateMutexW(nullptr, TRUE, L"Hyler_SingleInstance_Mutex");
    bool alreadyRunning = (GetLastError() == ERROR_ALREADY_EXISTS);

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::vector<std::string> argsUtf8;
    if (argv && argc > 1) {
        for (int i = 1; i < argc; ++i) {
            int len = WideCharToMultiByte(CP_UTF8, 0, argv[i], -1, nullptr, 0, nullptr, nullptr);
            if (len > 0) {
                std::string s(len - 1, 0);
                WideCharToMultiByte(CP_UTF8, 0, argv[i], -1, &s[0], len, nullptr, nullptr);
                argsUtf8.push_back(std::move(s));
            }
        }
    }
    if (argv) LocalFree(argv);

    if (alreadyRunning) {
        HWND hExisting = FindWindowW(L"Hyler_MainWindow", nullptr);
        if (hExisting) {
            if (!argsUtf8.empty()) {
                std::string joined;
                for (size_t i = 0; i < argsUtf8.size(); ++i) {
                    if (i > 0) joined += '\n';
                    joined += argsUtf8[i];
                }
                COPYDATASTRUCT cds = {};
                cds.dwData = 0x48594C52; // 'HYLR'
                cds.cbData = static_cast<DWORD>(joined.size() + 1);
                cds.lpData = const_cast<char*>(joined.c_str());
                SendMessageW(hExisting, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&cds));
            }
            if (IsIconic(hExisting)) ShowWindow(hExisting, SW_RESTORE);
            SetForegroundWindow(hExisting);
        }
        if (hMutex) CloseHandle(hMutex);
        return 0;
    }

    INITCOMMONCONTROLSEX icc = {};
    icc.dwSize = sizeof(INITCOMMONCONTROLSEX);
    icc.dwICC = ICC_STANDARD_CLASSES | ICC_BAR_CLASSES;
    InitCommonControlsEx(&icc);

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    MainWindow window;
    if (!window.create(1280, 720)) {
        MessageBoxW(nullptr, L"Failed to create main window", L"Error", MB_OK | MB_ICONERROR);
        if (hMutex) CloseHandle(hMutex);
        return 1;
    }

    window.show(nCmdShow);

    if (!argsUtf8.empty()) {
        window.openMediaList(argsUtf8);
    }

    MSG msg = {};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (hMutex) {
        ReleaseMutex(hMutex);
        CloseHandle(hMutex);
    }
    return static_cast<int>(msg.wParam);
}
