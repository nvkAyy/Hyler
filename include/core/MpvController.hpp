#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mpv/client.h>
#include <string>
#include <functional>
#include <vector>

// Custom message to notify the UI window that mpv has events ready
constexpr UINT WM_MPV_WAKEUP = WM_USER + 101;

class MpvController {
public:
    struct Callbacks {
        std::function<void(bool isPlaying)> onPlaybackState;
        std::function<void(double seconds)> onPositionChanged;
        std::function<void(double seconds)> onDurationChanged;
        std::function<void(double volume)> onVolumeChanged;
        std::function<void(double speed)> onSpeedChanged;
        std::function<void(int64_t width, int64_t height)> onResolutionChanged;
        std::function<void(const std::string& title)> onFileLoaded;
        std::function<void()> onTrackEnded;
        std::function<void(const std::string& errorMessage)> onPlaybackError;
        std::function<void()> onLoadingStarted;
        std::function<void(const std::string& filePath)> onScreenshotTaken;
    };

    MpvController();
    ~MpvController();

    // Non-copyable
    MpvController(const MpvController&) = delete;
    MpvController& operator=(const MpvController&) = delete;

    void setCallbacks(Callbacks cbs);
    bool initialize(HWND videoHwnd, HWND notifyHwnd);
    void processMpvEvents();

    void loadFile(const std::string& pathOrUrl);
    void reloadCurrent(double startSeconds = -1.0);
    void setLoopFile(bool loop);
    void togglePlayPause();
    void setPause(bool pause);
    void seek(double seconds);
    void seekRelative(double offsetSeconds);
    void seekPercent(int percent);
    void frameStepForward();
    void frameStepBackward();

    void setVolume(double volume);
    void changeVolumeRelative(double delta);
    void setEqualizerGain(int bandIndex, double gainDb);
    void setEqualizerAll(double preampDb, const std::vector<double>& gains);
    void setPreamp(double db);

    void takeScreenshot(const std::string& filePath);
    void setVideoQuality(const std::string& qualityPreset);
    std::string getVideoQuality() const { return m_qualityPreset; }
    std::string getCurrentMedia() const { return m_currentMedia; }

    void cycleSubtitles();
    void toggleSubtitles(bool visible);
    void adjustSubDelay(double deltaSeconds);
    void resetSubDelay();
    double getSubDelay() const;
    void setSubStyle(int fontSize, const std::string& colorHex, int bgOpacityPercent);
    std::string getSubtitleTrackInfo() const;

    void cycleAudioTrack();
    std::string getAudioTrackInfo() const;

    void cycleSpeed();
    void adjustSpeed(double delta);
    double getSpeed() const { return m_speed; }

    // A-B Repeat Loop
    void setAbLoopA();
    void setAbLoopB();
    void clearAbLoop();
    int getAbLoopState() const { return m_abLoopState; } // 0=none, 1=A set, 2=A-B active
    double getAbLoopA() const { return m_abLoopA; }
    double getAbLoopB() const { return m_abLoopB; }

    // Clip Recording
    bool toggleRecording(const std::string& outPath);
    bool isRecording() const { return m_isRecording; }

    int64_t getVideoWidth() const { return m_videoWidth; }
    int64_t getVideoHeight() const { return m_videoHeight; }
    std::string getResolutionLabel() const;
    std::string getShortResolution() const;
    std::string getPlaybackInfoString() const;
    std::string getDetailedStatsString() const;

    bool isPlaying() const { return !m_paused; }
    double getDuration() const { return m_duration; }
    double getPosition() const { return m_position; }
    double getVolume() const { return m_volume; }

private:
    static void onMpvWakeup(void* ctx);

    mpv_handle* m_mpv{nullptr};
    HWND m_notifyHwnd{nullptr};
    Callbacks m_callbacks;

    bool m_paused{true};
    double m_position{0.0};
    double m_duration{0.0};
    double m_volume{100.0};
    double m_speed{1.0};
    int64_t m_videoWidth{0};
    int64_t m_videoHeight{0};
    std::string m_videoFormat;
    double m_fps{0.0};
    std::string m_qualityPreset{"auto"};
    std::string m_currentMedia;
    std::string m_lastYtdlError;

    double m_eqPreamp{0.0};
    double m_eqGains[10]{0.0};
    int m_abLoopState{0};
    double m_abLoopA{0.0};
    double m_abLoopB{0.0};
    bool m_isRecording{false};
    void applyAudioFilters();
};
