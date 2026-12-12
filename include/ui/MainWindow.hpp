#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
#include "core/MpvController.hpp"
#include "core/PlaylistModel.hpp"
#include "ui/VideoWidget.hpp"
#include "ui/ControlBar.hpp"
#include "ui/EqualizerDialog.hpp"
#include "ui/OsdOverlay.hpp"
#include "ui/PlaylistSidebar.hpp"

class MainWindow {
public:
    MainWindow();
    ~MainWindow();

    bool create(int width = 1280, int height = 720);
    void show(int nCmdShow = SW_SHOWNORMAL);
    void openMedia(const std::string& pathOrUrl);
    void openMediaList(const std::vector<std::string>& pathsOrUrls);
    HWND getHandle() const { return m_hWnd; }

private:
    static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void onResize(int width, int height);
    void onDropFiles(HDROP hDrop);
    void openFileDialog();
    void openMultipleFilesDirect();
    void openFolderDialog();
    void openUrlDialog();
    void takeScreenshot(bool silentBurst = false);
    void quickDeleteLatestScreenshot();
    void quickRestoreLatestScreenshot();
    void openScreenshotSelector(bool restoreTrashMode);
    void openSubtitleConfigDialog();
    void openSettingsDialog();
    void openBackdropGalleryDialog();
    void toggleFullScreen();
    void showEqualizerDialog();
    void openQualityDialog();
    void showScreenshotPromptDialog(const std::wstring& filename, const std::wstring& fullPath, const std::wstring& folderPath);
    void togglePlaylistSidebar();
    void toggleStatsOverlay();
    void toggleRecording();
    void toggleTimeFormat();

    void cycleLoopMode();
    void toggleShuffle();
    void toggleAutoRefresh();
    void refreshCurrentMedia(bool preservePosition);
    void playTrack(const std::string& pathOrUrl);
    void playFiles(const std::vector<std::string>& files);
    void playNextTrack();
    void playPreviousTrack();
    void updateWatchedFileInfo(const std::string& path);
    void checkAutoRefresh();
    void saveActivePlaylist();
    void loadPlaylistByName(const std::string& name);
    void createNewPlaylistDialog();
    void deleteActivePlaylist();
    void openImportYouTubePlaylistDialog();
    void startYouTubePlaylistImport(const std::string& url, const std::string& targetPlaylistName);
    void applyThemeEverywhere();
    void paintTitlebar(HDC hdc, int width);
    bool dismissActiveModalOrSelector();

    struct ScreenshotRecord {
        std::wstring filename;
        std::wstring originalPath;
        std::wstring trashPath;
    };

    HWND m_hWnd{nullptr};
    HWND m_hScreenshotPrompt{nullptr};
    HWND m_hActiveModal{nullptr}; // Tracks non-modal/selector window for Smart Esc
    std::unique_ptr<MpvController> m_controller;
    std::unique_ptr<VideoWidget> m_videoWidget;
    std::unique_ptr<ControlBar> m_controlBar;
    std::unique_ptr<EqualizerDialog> m_eqDialog;
    std::unique_ptr<OsdOverlay> m_osdOverlay;
    std::unique_ptr<PlaylistSidebar> m_playlistSidebar;
    PlaylistModel m_playlist;

    bool m_initialized{false};
    bool m_isFullScreen{false};
    bool m_hasMedia{false};
    bool m_showStats{false};
    bool m_burstKeyDown{false};
    int m_seekStepSeconds{10};
    bool m_doubleClickFullscreen{true};
    bool m_timeRemainingMode{false};

    RECT m_savedWindowRect{0, 0, 0, 0};
    DWORD m_savedStyle{0};
    DWORD m_savedExStyle{0};

    // Custom frameless titlebar rects
    static constexpr int TITLEBAR_HEIGHT = 34;
    RECT m_rcTitleBtnBackdrops{0, 0, 0, 0};
    RECT m_rcTitleBtnPlaylist{0, 0, 0, 0};
    RECT m_rcTitleBtnSettings{0, 0, 0, 0};
    RECT m_rcTitleBtnMin{0, 0, 0, 0};
    RECT m_rcTitleBtnMax{0, 0, 0, 0};
    RECT m_rcTitleBtnClose{0, 0, 0, 0};
    int m_hoveredTitleBtn{0}; // 1=Backdrops, 2=Playlist, 3=Settings, 4=Min, 5=Max, 6=Close

    std::vector<std::string> m_pendingMediaList;
    std::string m_currentTitle;
    std::string m_activePlaylistName{"Default"};
    double m_lastVolumeBeforeMute{100.0};
    int m_loopMode{0}; // 0=Off, 1=One, 2=All, 3=A-B
    bool m_autoRefresh{false};
    std::filesystem::file_time_type m_watchedFileTime{};
    uintmax_t m_watchedFileSize{0};
    bool m_hasWatchedFile{false};
    int m_streamRetryCount{0};

    std::vector<ScreenshotRecord> m_sessionScreenshots;
    std::vector<ScreenshotRecord> m_sessionTrash;
};
