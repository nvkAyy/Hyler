
#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>

class OsdOverlay {
public:
    OsdOverlay();
    ~OsdOverlay();

    bool create(HWND parentHwnd);
    void updateBounds(int x, int y, int width, int height);
    void setPlaybackState(bool isPlaying);
    void setResolutionInfo(const std::wstring& resInfo);
    void showPlayIcon();
    void showPauseIcon();
    void showSeekIcon(bool forward);
    void showScreenshotPrompt(const std::wstring& filename, const std::wstring& folderPath);
    void showToast(const std::wstring& title, const std::wstring& subtitle, COLORREF accentColor = 0);
    void setStatsOverlay(bool visible, const std::wstring& statsText);
    void setRecordingIndicator(bool recording);
    void setMediaTitle(const std::wstring& title, const std::wstring& subtitle);
    void showHeader(bool show);
    void hide();

private:
    static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
    void paint(HDC hdc, int width, int height);

    HWND m_hWnd{nullptr};
    HWND m_parentHwnd{nullptr};

    HFONT m_hFontHeaderTitle{nullptr};
    HFONT m_hFontHeaderSub{nullptr};
    HFONT m_hFontTitle{nullptr};
    HFONT m_hFontBody{nullptr};
    HFONT m_hFontSmall{nullptr};

    enum class CenterIcon { None, Play, Pause, SeekBack, SeekForward };
    CenterIcon m_centerIcon{CenterIcon::None};

    bool m_showScreenshotPrompt{false};
    std::wstring m_screenshotFile;
    std::wstring m_screenshotFolder;

    bool m_showToast{false};
    std::wstring m_toastTitle;
    std::wstring m_toastSub;
    COLORREF m_toastAccent{0};

    bool m_showStats{false};
    std::wstring m_statsText;
    bool m_isRecording{false};

    bool m_showHeader{false};
    bool m_isPaused{false};
    std::wstring m_mediaTitle;
    std::wstring m_mediaSubtitle;
    std::wstring m_resolutionInfo;
};

