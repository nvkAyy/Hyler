#include "core/SettingsManager.hpp"
#include <windows.h>
#include <shlobj.h>
#include <sstream>
#include <iomanip>
#include <filesystem>
#include <algorithm>

namespace fs = std::filesystem;

SettingsManager& SettingsManager::instance() {
    static SettingsManager inst;
    return inst;
}

SettingsManager::SettingsManager() {
    m_iniPath = getIniPath();
}

std::wstring SettingsManager::getIniPath() const {
    if (!m_iniPath.empty()) return m_iniPath;

    wchar_t appData[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, appData))) {
        fs::path p(appData);
        p /= L"Hyler";
        std::error_code ec;
        if (!fs::exists(p, ec)) {
            fs::path oldP(appData);
            oldP /= L"NativeVideoPlayer";
            if (fs::exists(oldP, ec)) {
                fs::copy(oldP, p, fs::copy_options::recursive, ec);
            } else {
                fs::create_directories(p, ec);
            }
        }
        p /= L"settings.ini";
        m_iniPath = p.wstring();
        return m_iniPath;
    }
    return L"settings.ini";
}

void SettingsManager::setVolume(double volume) {
    std::wstring s = std::to_wstring(volume);
    WritePrivateProfileStringW(L"Audio", L"Volume", s.c_str(), m_iniPath.c_str());
}

double SettingsManager::getVolume() const {
    wchar_t buf[64];
    GetPrivateProfileStringW(L"Audio", L"Volume", L"100.0", buf, 64, m_iniPath.c_str());
    try {
        return std::stod(buf);
    } catch (...) {
        return 100.0;
    }
}

void SettingsManager::setMuted(bool muted) {
    WritePrivateProfileStringW(L"Audio", L"Muted", muted ? L"1" : L"0", m_iniPath.c_str());
}

bool SettingsManager::isMuted() const {
    return GetPrivateProfileIntW(L"Audio", L"Muted", 0, m_iniPath.c_str()) != 0;
}

void SettingsManager::setEqualizerGains(const std::vector<double>& gains) {
    std::wostringstream ss;
    for (size_t i = 0; i < gains.size(); ++i) {
        if (i > 0) ss << L",";
        ss << gains[i];
    }
    WritePrivateProfileStringW(L"Audio", L"EqGains", ss.str().c_str(), m_iniPath.c_str());
}

std::vector<double> SettingsManager::getEqualizerGains() const {
    wchar_t buf[256];
    GetPrivateProfileStringW(L"Audio", L"EqGains", L"", buf, 256, m_iniPath.c_str());
    std::wstring str(buf);
    if (str.empty()) {
        return std::vector<double>(10, 0.0);
    }

    std::vector<double> gains;
    std::wstringstream ss(str);
    std::wstring item;
    while (std::getline(ss, item, L',')) {
        try {
            gains.push_back(std::stod(item));
        } catch (...) {
            gains.push_back(0.0);
        }
    }
    while (gains.size() < 10) gains.push_back(0.0);
    return gains;
}

void SettingsManager::setResumePlayback(bool enable) {
    WritePrivateProfileStringW(L"General", L"ResumePlayback", enable ? L"1" : L"0", m_iniPath.c_str());
}

bool SettingsManager::getResumePlayback() const {
    return GetPrivateProfileIntW(L"General", L"ResumePlayback", 1, m_iniPath.c_str()) != 0;
}

void SettingsManager::setVideoQuality(const std::string& quality) {
    std::wstring wq(quality.begin(), quality.end());
    WritePrivateProfileStringW(L"General", L"VideoQuality", wq.c_str(), m_iniPath.c_str());
}

std::string SettingsManager::getVideoQuality() const {
    wchar_t buf[64];
    GetPrivateProfileStringW(L"General", L"VideoQuality", L"auto", buf, 64, m_iniPath.c_str());
    int len = WideCharToMultiByte(CP_UTF8, 0, buf, -1, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return "auto";
    std::string result(len - 1, 0);
    WideCharToMultiByte(CP_UTF8, 0, buf, -1, &result[0], len, nullptr, nullptr);
    return result;
}

void SettingsManager::setLoopMode(int mode) {
    WritePrivateProfileStringW(L"Playback", L"LoopMode", std::to_wstring(mode).c_str(), m_iniPath.c_str());
}

int SettingsManager::getLoopMode() const {
    return GetPrivateProfileIntW(L"Playback", L"LoopMode", 0, m_iniPath.c_str());
}

void SettingsManager::setShuffle(bool enabled) {
    WritePrivateProfileStringW(L"Playback", L"Shuffle", enabled ? L"1" : L"0", m_iniPath.c_str());
}

bool SettingsManager::getShuffle() const {
    return GetPrivateProfileIntW(L"Playback", L"Shuffle", 0, m_iniPath.c_str()) != 0;
}

void SettingsManager::setAutoRefresh(bool enabled) {
    WritePrivateProfileStringW(L"Playback", L"AutoRefresh", enabled ? L"1" : L"0", m_iniPath.c_str());
}

bool SettingsManager::getAutoRefresh() const {
    return GetPrivateProfileIntW(L"Playback", L"AutoRefresh", 0, m_iniPath.c_str()) != 0;
}

void SettingsManager::setSeekStepSeconds(int seconds) {
    WritePrivateProfileStringW(L"Playback", L"SeekStep", std::to_wstring(seconds).c_str(), m_iniPath.c_str());
}

int SettingsManager::getSeekStepSeconds() const {
    int v = GetPrivateProfileIntW(L"Playback", L"SeekStep", 10, m_iniPath.c_str());
    return (v == 1 || v == 5 || v == 10) ? v : 10;
}

void SettingsManager::setDoubleClickFullscreen(bool enabled) {
    WritePrivateProfileStringW(L"Playback", L"DoubleClickFullscreen", enabled ? L"1" : L"0", m_iniPath.c_str());
}

bool SettingsManager::getDoubleClickFullscreen() const {
    return GetPrivateProfileIntW(L"Playback", L"DoubleClickFullscreen", 1, m_iniPath.c_str()) != 0;
}

void SettingsManager::setThemeId(int themeId) {
    WritePrivateProfileStringW(L"Appearance", L"Theme", std::to_wstring(themeId).c_str(), m_iniPath.c_str());
}

int SettingsManager::getThemeId() const {
    return GetPrivateProfileIntW(L"Appearance", L"Theme", 1, m_iniPath.c_str());
}

void SettingsManager::setAccentId(int accentId) {
    WritePrivateProfileStringW(L"Appearance", L"Accent", std::to_wstring(accentId).c_str(), m_iniPath.c_str());
}

int SettingsManager::getAccentId() const {
    return GetPrivateProfileIntW(L"Appearance", L"Accent", 2, m_iniPath.c_str()); // 2 = Electric Violet
}

void SettingsManager::setMotionProfile(int profile) {
    WritePrivateProfileStringW(L"Appearance", L"Motion", std::to_wstring(profile).c_str(), m_iniPath.c_str());
}

int SettingsManager::getMotionProfile() const {
    return GetPrivateProfileIntW(L"Appearance", L"Motion", 0, m_iniPath.c_str());
}

void SettingsManager::setBrandTypography(bool enabled) {
    WritePrivateProfileStringW(L"Appearance", L"BrandTypography", enabled ? L"1" : L"0", m_iniPath.c_str());
}

bool SettingsManager::getBrandTypography() const {
    return GetPrivateProfileIntW(L"Appearance", L"BrandTypography", 1, m_iniPath.c_str()) != 0;
}

void SettingsManager::setBackdropStyle(int style) {
    WritePrivateProfileStringW(L"Appearance", L"Backdrop", std::to_wstring(style).c_str(), m_iniPath.c_str());
}

int SettingsManager::getBackdropStyle() const {
    return GetPrivateProfileIntW(L"Appearance", L"Backdrop", 1, m_iniPath.c_str()); // 1 = Particles
}

void SettingsManager::setEqPreamp(double db) {
    WritePrivateProfileStringW(L"Audio", L"Preamp", std::to_wstring(db).c_str(), m_iniPath.c_str());
}

double SettingsManager::getEqPreamp() const {
    wchar_t buf[64];
    GetPrivateProfileStringW(L"Audio", L"Preamp", L"0.0", buf, 64, m_iniPath.c_str());
    try { return std::stod(buf); } catch (...) { return 0.0; }
}

void SettingsManager::setSubFontSize(int size) {
    WritePrivateProfileStringW(L"Subtitles", L"FontSize", std::to_wstring(size).c_str(), m_iniPath.c_str());
}

int SettingsManager::getSubFontSize() const {
    return GetPrivateProfileIntW(L"Subtitles", L"FontSize", 45, m_iniPath.c_str());
}

void SettingsManager::setSubColor(const std::string& hexColor) {
    std::wstring ws(hexColor.begin(), hexColor.end());
    WritePrivateProfileStringW(L"Subtitles", L"Color", ws.c_str(), m_iniPath.c_str());
}

std::string SettingsManager::getSubColor() const {
    wchar_t buf[32];
    GetPrivateProfileStringW(L"Subtitles", L"Color", L"#FFFFFF", buf, 32, m_iniPath.c_str());
    int len = WideCharToMultiByte(CP_UTF8, 0, buf, -1, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return "#FFFFFF";
    std::string res(len - 1, 0);
    WideCharToMultiByte(CP_UTF8, 0, buf, -1, &res[0], len, nullptr, nullptr);
    return res;
}

void SettingsManager::setSubBgOpacity(int percent) {
    WritePrivateProfileStringW(L"Subtitles", L"BgOpacity", std::to_wstring(percent).c_str(), m_iniPath.c_str());
}

int SettingsManager::getSubBgOpacity() const {
    return GetPrivateProfileIntW(L"Subtitles", L"BgOpacity", 40, m_iniPath.c_str());
}

void SettingsManager::setTimeRemainingMode(bool remaining) {
    WritePrivateProfileStringW(L"Playback", L"TimeRemaining", remaining ? L"1" : L"0", m_iniPath.c_str());
}

bool SettingsManager::getTimeRemainingMode() const {
    return GetPrivateProfileIntW(L"Playback", L"TimeRemaining", 0, m_iniPath.c_str()) != 0;
}

std::vector<std::string> SettingsManager::listPlaylists() const {
    std::vector<std::string> names;
    fs::path dir = fs::path(m_iniPath).parent_path() / L"playlists";
    std::error_code ec;
    fs::create_directories(dir, ec);
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (entry.is_regular_file(ec) && entry.path().extension() == L".m3u8") {
            auto u8 = entry.path().stem().u8string();
            names.emplace_back(reinterpret_cast<const char*>(u8.data()), u8.size());
        }
    }
    if (std::find(names.begin(), names.end(), "Default") == names.end()) {
        names.insert(names.begin(), "Default");
    }
    std::sort(names.begin(), names.end());
    return names;
}

std::string SettingsManager::getPlaylistFilePath(const std::string& name) const {
    fs::path dir = fs::path(m_iniPath).parent_path() / L"playlists";
    std::error_code ec;
    fs::create_directories(dir, ec);
    std::string safe = name.empty() ? "Default" : name;
    for (char& c : safe) {
        if (c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
            c = '_';
        }
    }
    int wlen = MultiByteToWideChar(CP_UTF8, 0, safe.c_str(), -1, nullptr, 0);
    std::wstring wname = (wlen > 0) ? std::wstring(wlen - 1, 0) : L"Default";
    if (wlen > 0) MultiByteToWideChar(CP_UTF8, 0, safe.c_str(), -1, &wname[0], wlen);
    fs::path full = dir / (wname + L".m3u8");
    auto u8 = full.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

void SettingsManager::setActivePlaylistName(const std::string& name) {
    int wlen = MultiByteToWideChar(CP_UTF8, 0, name.c_str(), -1, nullptr, 0);
    std::wstring wname = (wlen > 0) ? std::wstring(wlen - 1, 0) : L"Default";
    if (wlen > 0) MultiByteToWideChar(CP_UTF8, 0, name.c_str(), -1, &wname[0], wlen);
    WritePrivateProfileStringW(L"Playback", L"ActivePlaylist", wname.c_str(), m_iniPath.c_str());
}

std::string SettingsManager::getActivePlaylistName() const {
    wchar_t buf[256] = {};
    GetPrivateProfileStringW(L"Playback", L"ActivePlaylist", L"Default", buf, 256, m_iniPath.c_str());
    int len = WideCharToMultiByte(CP_UTF8, 0, buf, -1, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return "Default";
    std::string res(len - 1, 0);
    WideCharToMultiByte(CP_UTF8, 0, buf, -1, &res[0], len, nullptr, nullptr);
    return res.empty() ? "Default" : res;
}

void SettingsManager::savePlaybackPosition(const std::string& filePath, double seconds) {
    std::wstring wPath(filePath.begin(), filePath.end());
    std::wstring s = std::to_wstring(seconds);
    WritePrivateProfileStringW(L"History", wPath.c_str(), s.c_str(), m_iniPath.c_str());
}

double SettingsManager::getPlaybackPosition(const std::string& filePath) const {
    std::wstring wPath(filePath.begin(), filePath.end());
    wchar_t buf[64];
    GetPrivateProfileStringW(L"History", wPath.c_str(), L"0.0", buf, 64, m_iniPath.c_str());
    try {
        return std::stod(buf);
    } catch (...) {
        return 0.0;
    }
}

void SettingsManager::addUrlHistory(const std::string& url, const std::string& title) {
    if (url.empty()) return;
    auto items = getUrlHistoryItems();
    std::string existingTitle = title.empty() ? url : title;

    // Check if url already exists
    for (auto it = items.begin(); it != items.end(); ++it) {
        if (it->url == url) {
            if (title.empty() && !it->title.empty() && it->title != it->url) {
                existingTitle = it->title;
            }
            items.erase(it);
            break;
        }
    }

    items.insert(items.begin(), { url, existingTitle });
    if (items.size() > 15) items.resize(15);

    // Write back
    WritePrivateProfileStringW(L"RecentUrls", nullptr, nullptr, m_iniPath.c_str());
    WritePrivateProfileStringW(L"RecentUrls", L"Count", std::to_wstring(items.size()).c_str(), m_iniPath.c_str());
    for (size_t i = 0; i < items.size(); ++i) {
        std::wstring keyU = L"Url" + std::to_wstring(i);
        std::wstring keyT = L"Title" + std::to_wstring(i);
        std::wstring valU(items[i].url.begin(), items[i].url.end());
        int wlen = MultiByteToWideChar(CP_UTF8, 0, items[i].title.c_str(), -1, nullptr, 0);
        std::wstring valT = (wlen > 0) ? std::wstring(wlen - 1, 0) : valU;
        if (wlen > 0) MultiByteToWideChar(CP_UTF8, 0, items[i].title.c_str(), -1, &valT[0], wlen);
        WritePrivateProfileStringW(L"RecentUrls", keyU.c_str(), valU.c_str(), m_iniPath.c_str());
        WritePrivateProfileStringW(L"RecentUrls", keyT.c_str(), valT.c_str(), m_iniPath.c_str());
    }
}

void SettingsManager::updateUrlTitle(const std::string& url, const std::string& title) {
    if (url.empty() || title.empty()) return;
    auto items = getUrlHistoryItems();
    bool changed = false;
    for (auto& item : items) {
        if (item.url == url) {
            item.title = title;
            changed = true;
            break;
        }
    }
    if (!changed) {
        // If not in history yet, add it
        addUrlHistory(url, title);
        return;
    }
    WritePrivateProfileStringW(L"RecentUrls", L"Count", std::to_wstring(items.size()).c_str(), m_iniPath.c_str());
    for (size_t i = 0; i < items.size(); ++i) {
        std::wstring keyU = L"Url" + std::to_wstring(i);
        std::wstring keyT = L"Title" + std::to_wstring(i);
        std::wstring valU(items[i].url.begin(), items[i].url.end());
        int wlen = MultiByteToWideChar(CP_UTF8, 0, items[i].title.c_str(), -1, nullptr, 0);
        std::wstring valT = (wlen > 0) ? std::wstring(wlen - 1, 0) : valU;
        if (wlen > 0) MultiByteToWideChar(CP_UTF8, 0, items[i].title.c_str(), -1, &valT[0], wlen);
        WritePrivateProfileStringW(L"RecentUrls", keyU.c_str(), valU.c_str(), m_iniPath.c_str());
        WritePrivateProfileStringW(L"RecentUrls", keyT.c_str(), valT.c_str(), m_iniPath.c_str());
    }
}

std::vector<SettingsManager::UrlHistoryItem> SettingsManager::getUrlHistoryItems() const {
    std::vector<UrlHistoryItem> result;
    int count = GetPrivateProfileIntW(L"RecentUrls", L"Count", 0, m_iniPath.c_str());
    for (int i = 0; i < count; ++i) {
        std::wstring keyU = L"Url" + std::to_wstring(i);
        std::wstring keyT = L"Title" + std::to_wstring(i);
        wchar_t bufU[2048] = {};
        wchar_t bufT[2048] = {};
        GetPrivateProfileStringW(L"RecentUrls", keyU.c_str(), L"", bufU, 2048, m_iniPath.c_str());
        GetPrivateProfileStringW(L"RecentUrls", keyT.c_str(), L"", bufT, 2048, m_iniPath.c_str());
        if (bufU[0] != L'\0') {
            int lenU = WideCharToMultiByte(CP_UTF8, 0, bufU, -1, nullptr, 0, nullptr, nullptr);
            std::string uStr = (lenU > 0) ? std::string(lenU - 1, 0) : "";
            if (lenU > 0) WideCharToMultiByte(CP_UTF8, 0, bufU, -1, &uStr[0], lenU, nullptr, nullptr);

            std::string tStr = uStr;
            if (bufT[0] != L'\0') {
                int lenT = WideCharToMultiByte(CP_UTF8, 0, bufT, -1, nullptr, 0, nullptr, nullptr);
                if (lenT > 0) {
                    tStr.assign(lenT - 1, 0);
                    WideCharToMultiByte(CP_UTF8, 0, bufT, -1, &tStr[0], lenT, nullptr, nullptr);
                }
            }
            result.push_back({ uStr, tStr });
        }
    }
    return result;
}

std::vector<std::string> SettingsManager::getUrlHistory() const {
    auto items = getUrlHistoryItems();
    std::vector<std::string> urls;
    for (const auto& it : items) urls.push_back(it.url);
    return urls;
}

void SettingsManager::clearUrlHistory() {
    WritePrivateProfileStringW(L"RecentUrls", nullptr, nullptr, m_iniPath.c_str());
}

void SettingsManager::addFileHistory(const std::string& filePath) {
    if (filePath.empty()) return;
    auto list = getFileHistory();
    // Remove if already exists
    list.erase(std::remove(list.begin(), list.end(), filePath), list.end());
    // Insert at front
    list.insert(list.begin(), filePath);
    if (list.size() > 15) list.resize(15);

    // Write back
    WritePrivateProfileStringW(L"RecentFiles", nullptr, nullptr, m_iniPath.c_str()); // clear section
    WritePrivateProfileStringW(L"RecentFiles", L"Count", std::to_wstring(list.size()).c_str(), m_iniPath.c_str());
    for (size_t i = 0; i < list.size(); ++i) {
        std::wstring key = L"File" + std::to_wstring(i);
        std::wstring val(filePath.begin(), filePath.end());
        // Use MultiByteToWideChar if utf-8
        int wlen = MultiByteToWideChar(CP_UTF8, 0, list[i].c_str(), -1, nullptr, 0);
        if (wlen > 0) {
            std::wstring wstr(wlen - 1, 0);
            MultiByteToWideChar(CP_UTF8, 0, list[i].c_str(), -1, &wstr[0], wlen);
            WritePrivateProfileStringW(L"RecentFiles", key.c_str(), wstr.c_str(), m_iniPath.c_str());
        }
    }
}

std::vector<std::string> SettingsManager::getFileHistory() const {
    std::vector<std::string> result;
    int count = GetPrivateProfileIntW(L"RecentFiles", L"Count", 0, m_iniPath.c_str());
    for (int i = 0; i < count; ++i) {
        std::wstring key = L"File" + std::to_wstring(i);
        wchar_t buf[2048] = {};
        GetPrivateProfileStringW(L"RecentFiles", key.c_str(), L"", buf, 2048, m_iniPath.c_str());
        if (buf[0] != L'\0') {
            int len = WideCharToMultiByte(CP_UTF8, 0, buf, -1, nullptr, 0, nullptr, nullptr);
            if (len > 0) {
                std::string s(len - 1, 0);
                WideCharToMultiByte(CP_UTF8, 0, buf, -1, &s[0], len, nullptr, nullptr);
                result.push_back(s);
            }
        }
    }
    return result;
}

void SettingsManager::clearFileHistory() {
    WritePrivateProfileStringW(L"RecentFiles", nullptr, nullptr, m_iniPath.c_str());
}
