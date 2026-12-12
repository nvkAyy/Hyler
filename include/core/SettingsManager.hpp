#pragma once

#include <string>
#include <vector>

class SettingsManager {
public:
    static SettingsManager& instance();

    void setVolume(double volume);
    double getVolume() const;

    void setMuted(bool muted);
    bool isMuted() const;

    void setEqualizerGains(const std::vector<double>& gains);
    std::vector<double> getEqualizerGains() const;

    void setResumePlayback(bool enable);
    bool getResumePlayback() const;

    void setVideoQuality(const std::string& quality);
    std::string getVideoQuality() const;

    void setLoopMode(int mode); // 0=Off, 1=One, 2=All
    int getLoopMode() const;

    void setShuffle(bool enabled);
    bool getShuffle() const;

    void setAutoRefresh(bool enabled);
    bool getAutoRefresh() const;

    void setSeekStepSeconds(int seconds); // 1, 5, 10
    int getSeekStepSeconds() const;

    void setDoubleClickFullscreen(bool enabled);
    bool getDoubleClickFullscreen() const;

    void setThemeId(int themeId); // 0=Obsidian, 1=OLED, 2=Light
    int getThemeId() const;

    void setAccentId(int accentId); // 0..4
    int getAccentId() const;

    void setMotionProfile(int profile); // 0=Balanced, 1=Showcase, 2=Reduced
    int getMotionProfile() const;

    void setBrandTypography(bool enabled);
    bool getBrandTypography() const;

    void setBackdropStyle(int style); // 0=DitherWaves, 1=Particles, 2=FaultyTerminal, 3=GridMotion, 4=MinimalistOled
    int getBackdropStyle() const;

    void setEqPreamp(double db);
    double getEqPreamp() const;

    void setSubFontSize(int size);
    int getSubFontSize() const;

    void setSubColor(const std::string& hexColor);
    std::string getSubColor() const;

    void setSubBgOpacity(int percent); // 0..100
    int getSubBgOpacity() const;

    void setTimeRemainingMode(bool remaining);
    bool getTimeRemainingMode() const;

    std::vector<std::string> listPlaylists() const;
    std::string getPlaylistFilePath(const std::string& name) const;
    void setActivePlaylistName(const std::string& name);
    std::string getActivePlaylistName() const;

    void savePlaybackPosition(const std::string& filePath, double seconds);
    double getPlaybackPosition(const std::string& filePath) const;

    struct UrlHistoryItem {
        std::string url;
        std::string title;
    };

    void addUrlHistory(const std::string& url, const std::string& title = "");
    void updateUrlTitle(const std::string& url, const std::string& title);
    std::vector<UrlHistoryItem> getUrlHistoryItems() const;
    std::vector<std::string> getUrlHistory() const;
    void clearUrlHistory();

    void addFileHistory(const std::string& filePath);
    std::vector<std::string> getFileHistory() const;
    void clearFileHistory();

private:
    SettingsManager();
    std::wstring getIniPath() const;

    mutable std::wstring m_iniPath;
};
