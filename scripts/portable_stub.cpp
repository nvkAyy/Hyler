#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shlobj.h>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

namespace {
bool extractResource(int resId, const fs::path& outPath) {
    HRSRC hRes = FindResourceW(nullptr, MAKEINTRESOURCEW(resId), RT_RCDATA);
    if (!hRes) return false;
    DWORD size = SizeofResource(nullptr, hRes);
    HGLOBAL hData = LoadResource(nullptr, hRes);
    if (!hData) return false;
    const void* ptr = LockResource(hData);
    if (!ptr) return false;

    std::error_code ec;
    if (fs::exists(outPath, ec) && fs::file_size(outPath, ec) == size) {
        return true; // Already extracted and matching size
    }

    std::ofstream out(outPath, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) return false;
    out.write(static_cast<const char*>(ptr), size);
    return out.good();
}
} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR pCmdLine, int) {
    wchar_t localAppData[MAX_PATH] = {};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localAppData))) {
        return 1;
    }

    fs::path appDir = fs::path(localAppData) / L"Hyler" / L"app";
    std::error_code ec;
    fs::create_directories(appDir, ec);

    extractResource(201, appDir / L"Hyler.exe");
    extractResource(202, appDir / L"mpv.dll");
    extractResource(203, appDir / L"yt-dlp.exe");
    extractResource(204, appDir / L"yt-dlp.conf");

    fs::path exePath = appDir / L"Hyler.exe";
    std::wstring cmd = L"\"" + exePath.wstring() + L"\"";
    if (pCmdLine && *pCmdLine) {
        cmd += L" ";
        cmd += pCmdLine;
    }

    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = {};
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, appDir.c_str(), &si, &pi)) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
    return 0;
}
