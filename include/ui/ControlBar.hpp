#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <functional>
#include <string>

class ControlBar {
public:
    ControlBar();
    ~ControlBar();

    bool create(HWND parentHwnd, int x, int y, int width, int height);
    HWND getHandle() const { return m_hWnd; }
    void setBounds(int x, int y, int width, int height);
    void setFloatingFullscreen(bool floating, int screenX, int screenY, int width);
    void show(bool visible);

    void setPlaybackState(bool isPlaying);
    void setDuration(double durationSeconds);
    void setPosition(double positionSeconds);
    void setVolume(double volume);
    void setSpeed(double speed);
    void setMuted(bool muted);
    void setFullScreenState(bool isFullScreen);
    void setQualityLabel(const std::string& label);
    void setLoopMode(int mode); // 0=Off, 1=One, 2=All, 3=A-B
    void setShuffleState(bool enabled);
    void setAutoRefreshState(bool enabled);
    void setTimeRemainingMode(bool remaining);
    void refreshTheme();

    // Callbacks
    void setOnTimeFormatToggled(std::function<void()> cb) { m_onTimeFormatToggled = std::move(cb); }
    void setOnPlayPause(std::function<void()> cb) { m_onPlayPause = std::move(cb); }
    void setOnSeek(std::function<void(double)> cb) { m_onSeek = std::move(cb); }
    void setOnSeekRelative(std::function<void(double)> cb) { m_onSeekRelative = std::move(cb); }
    void setOnVolume(std::function<void(double)> cb) { m_onVolume = std::move(cb); }
    void setOnMute(std::function<void()> cb) { m_onMute = std::move(cb); }
    void setOnSubtitles(std::function<void()> cb) { m_onSubtitles = std::move(cb); }
    void setOnSpeed(std::function<void()> cb) { m_onSpeed = std::move(cb); }
    void setOnLoopClicked(std::function<void()> cb) { m_onLoopClicked = std::move(cb); }
    void setOnShuffleClicked(std::function<void()> cb) { m_onShuffleClicked = std::move(cb); }
    void setOnAutoRefreshClicked(std::function<void()> cb) { m_onAutoRefreshClicked = std::move(cb); }
    void setOnOpenFile(std::function<void()> cb) { m_onOpenFile = std::move(cb); }
    void setOnOpenUrl(std::function<void()> cb) { m_onOpenUrl = std::move(cb); }
    void setOnScreenshot(std::function<void()> cb) { m_onScreenshot = std::move(cb); }
    void setOnEqualizer(std::function<void()> cb) { m_onEqualizer = std::move(cb); }
    void setOnQualityClicked(std::function<void()> cb) { m_onQualityClicked = std::move(cb); }
    void setOnFullscreen(std::function<void()> cb) { m_onFullscreen = std::move(cb); }

    int getHeight() const { return 84; }

private:
    static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
    void paint(HDC hdc, int width, int height);
    std::wstring formatTime(double seconds);
    void handleMouseMove(int x, int y);
    void handleMouseDown(int x, int y);
    void handleMouseUp(int x, int y);

    enum class ButtonId {
        None,
        SkipBack10,
        PlayPause,
        SkipFwd10,
        Mute,
        Loop,
        Shuffle,
        AutoRefresh,
        Subtitles,
        Speed,
        Quality,
        Equalizer,
        Screenshot,
        OpenFile,
        OpenUrl,
        Fullscreen
    };

    HWND m_hWnd{nullptr};
    HWND m_parentHwnd{nullptr};

    HFONT m_hFontNormal{nullptr};
    HFONT m_hFontBold{nullptr};
    HFONT m_hFontSmall{nullptr};

    double m_currentDuration{0.0};
    double m_currentPosition{0.0};
    double m_volume{100.0};
    bool m_userIsSeeking{false};
    bool m_userIsVoluming{false};
    bool m_isPlaying{false};
    bool m_isFullScreen{false};

    // Hit-testing rects
    RECT m_rcSeekTrack{0, 0, 0, 0};
    RECT m_rcVolTrack{0, 0, 0, 0};
    RECT m_rcTime{0, 0, 0, 0};
    RECT m_rcBtnSkipBack10{0, 0, 0, 0};
    RECT m_rcBtnPlayPause{0, 0, 0, 0};
    RECT m_rcBtnSkipFwd10{0, 0, 0, 0};
    RECT m_rcBtnMute{0, 0, 0, 0};
    RECT m_rcBtnLoop{0, 0, 0, 0};
    RECT m_rcBtnShuffle{0, 0, 0, 0};
    RECT m_rcBtnAutoRefresh{0, 0, 0, 0};
    RECT m_rcBtnSubtitles{0, 0, 0, 0};
    RECT m_rcBtnSpeed{0, 0, 0, 0};
    RECT m_rcBtnQuality{0, 0, 0, 0};
    RECT m_rcBtnEqualizer{0, 0, 0, 0};
    RECT m_rcBtnScreenshot{0, 0, 0, 0};
    RECT m_rcBtnOpenFile{0, 0, 0, 0};
    RECT m_rcBtnOpenUrl{0, 0, 0, 0};
    RECT m_rcBtnFullscreen{0, 0, 0, 0};

    std::wstring m_qualityText{L"AUTO"};
    std::wstring m_speedText{L"1.0x"};
    bool m_isMuted{false};
    int m_loopMode{0};
    bool m_isShuffled{false};
    bool m_isAutoRefresh{false};
    bool m_timeRemainingMode{false};

    ButtonId m_hoveredBtn{ButtonId::None};
    ButtonId m_pressedBtn{ButtonId::None};
    bool m_seekHovered{false};
    bool m_volHovered{false};
    bool m_trackingMouse{false};

    std::function<void()> m_onPlayPause;
    std::function<void(double)> m_onSeek;
    std::function<void(double)> m_onSeekRelative;
    std::function<void(double)> m_onVolume;
    std::function<void()> m_onMute;
    std::function<void()> m_onSubtitles;
    std::function<void()> m_onSpeed;
    std::function<void()> m_onLoopClicked;
    std::function<void()> m_onShuffleClicked;
    std::function<void()> m_onAutoRefreshClicked;
    std::function<void()> m_onOpenFile;
    std::function<void()> m_onOpenUrl;
    std::function<void()> m_onScreenshot;
    std::function<void()> m_onEqualizer;
    std::function<void()> m_onQualityClicked;
    std::function<void()> m_onFullscreen;
    std::function<void()> m_onTimeFormatToggled;
};
