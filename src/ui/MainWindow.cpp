#include "ui/MainWindow.hpp"
#include "ui/MainWindowHelpers.hpp"
#include "ui/Theme.hpp"
#include "core/SettingsManager.hpp"
#include <dwmapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <windowsx.h>
#include <algorithm>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <thread>

namespace fs = std::filesystem;
using namespace HylerUi;

namespace {
constexpr const wchar_t* MAIN_WINDOW_CLASS = L"Hyler_MainWindow";
constexpr UINT_PTR RESET_TITLE_TIMER_ID = 5001;
constexpr UINT_PTR FULLSCREEN_AUTOHIDE_TIMER_ID = 5002;
constexpr UINT_PTR AUTO_REFRESH_TIMER_ID = 5003;
constexpr UINT_PTR STREAM_RETRY_TIMER_ID = 5004;
constexpr UINT_PTR BURST_CAPTURE_TIMER_ID = 5005;
constexpr UINT_PTR STATS_UPDATE_TIMER_ID = 5006;
constexpr UINT_PTR FULLSCREEN_HOVER_POLL_TIMER_ID = 5007;

constexpr UINT AUTOHIDE_DELAY_MS = 2500;
constexpr UINT AUTO_REFRESH_INTERVAL_MS = 2000;
constexpr UINT BURST_INTERVAL_MS = 160;
constexpr UINT STATS_INTERVAL_MS = 750;
constexpr UINT WM_YT_PLAYLIST_READY = WM_USER + 102;

struct ImportedYtPlaylist {
    std::string targetName;
    std::vector<PlaylistItem> items;
};
} // namespace

MainWindow::MainWindow()
    : m_controller(std::make_unique<MpvController>()),
      m_videoWidget(std::make_unique<VideoWidget>()),
      m_controlBar(std::make_unique<ControlBar>()),
      m_eqDialog(std::make_unique<EqualizerDialog>()),
      m_osdOverlay(std::make_unique<OsdOverlay>()),
      m_playlistSidebar(std::make_unique<PlaylistSidebar>()) {}

MainWindow::~MainWindow() {
    if (m_hScreenshotPrompt && IsWindow(m_hScreenshotPrompt)) {
        DestroyWindow(m_hScreenshotPrompt);
        m_hScreenshotPrompt = nullptr;
    }
    if (m_hWnd) {
        DestroyWindow(m_hWnd);
        m_hWnd = nullptr;
    }
}

bool MainWindow::create(int width, int height) {
    // Load and apply theme before creating windows
    auto& sm = SettingsManager::instance();
    Theme::apply(
        static_cast<Theme::ThemeId>(sm.getThemeId()),
        static_cast<Theme::AccentId>(sm.getAccentId()),
        static_cast<Theme::MotionProfile>(sm.getMotionProfile()),
        sm.getBrandTypography()
    );

    static bool classRegistered = false;
    if (!classRegistered) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(WNDCLASSEXW);
        wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
        wc.lpfnWndProc = MainWindow::WndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(101));
        wc.hIconSm = wc.hIcon;
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.hbrBackground = nullptr;
        wc.lpszClassName = MAIN_WINDOW_CLASS;
        if (!RegisterClassExW(&wc)) {
            return false;
        }
        classRegistered = true;
    }

    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int x = (screenW - width) / 2;
    int y = (screenH - height) / 2;

    m_hWnd = CreateWindowExW(
        WS_EX_ACCEPTFILES,
        MAIN_WINDOW_CLASS,
        L"Hyler",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        x, y, width, height,
        nullptr,
        nullptr,
        GetModuleHandleW(nullptr),
        this
    );

    if (!m_hWnd) return false;

    // Trigger WM_NCCALCSIZE for frameless window polish
    SetWindowPos(m_hWnd, nullptr, 0, 0, 0, 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

    RECT rc;
    GetClientRect(m_hWnd, &rc);
    int clientW = rc.right - rc.left;
    int clientH = rc.bottom - rc.top;
    int cbHeight = m_controlBar->getHeight();
    int vidTop = TITLEBAR_HEIGHT;
    int vidH = clientH - cbHeight - vidTop;

    if (!m_videoWidget->create(m_hWnd, 0, vidTop, clientW, vidH)) return false;
    if (!m_controlBar->create(m_hWnd, 0, clientH - cbHeight, clientW, cbHeight)) return false;
    if (!m_playlistSidebar->create(m_hWnd, clientW - m_playlistSidebar->getWidth(), vidTop, m_playlistSidebar->getWidth(), vidH)) return false;
    m_osdOverlay->create(m_hWnd);

    // Load settings
    m_seekStepSeconds = sm.getSeekStepSeconds();
    m_doubleClickFullscreen = sm.getDoubleClickFullscreen();
    m_timeRemainingMode = sm.getTimeRemainingMode();
    m_controlBar->setTimeRemainingMode(m_timeRemainingMode);
    m_videoWidget->setBackdropStyle(sm.getBackdropStyle());

    // VideoWidget click & hover callbacks
    m_videoWidget->setOnClick([this]() {
        m_controller->togglePlayPause();
    });
    m_videoWidget->setOnDoubleClick([this]() {
        m_controller->togglePlayPause();
    });
    m_videoWidget->setOnMouseMove([this]() {
        // Bottom-edge hover in fullscreen is handled smoothly by FULLSCREEN_HOVER_POLL_TIMER_ID
    });

    // PlaylistSidebar callbacks
    m_playlistSidebar->setOnPlayIndex([this](int idx) {
        m_playlist.setCurrentIndex(idx);
        std::string track = m_playlist.currentTrack();
        if (!track.empty()) playTrack(track);
        m_playlistSidebar->syncFromModel(m_playlist);
    });
    m_playlistSidebar->setOnRemoveIndex([this](int idx) {
        m_playlist.removeAt(idx);
        saveActivePlaylist();
        m_playlistSidebar->syncFromModel(m_playlist);
    });
    m_playlistSidebar->setOnAddFiles([this]() { openMultipleFilesDirect(); });
    m_playlistSidebar->setOnClearAll([this]() {
        m_playlist.clear();
        saveActivePlaylist();
        m_playlistSidebar->syncFromModel(m_playlist);
    });
    m_playlistSidebar->setOnSelectPlaylist([this](const std::string& name) {
        loadPlaylistByName(name);
    });
    m_playlistSidebar->setOnNewPlaylist([this]() {
        createNewPlaylistDialog();
    });
    m_playlistSidebar->setOnDeletePlaylist([this]() {
        deleteActivePlaylist();
    });
    m_playlistSidebar->setOnImportYouTube([this]() {
        openImportYouTubePlaylistDialog();
    });

    // ControlBar callbacks
    m_controlBar->setOnPlayPause([this]() { m_controller->togglePlayPause(); });
    m_controlBar->setOnSeek([this](double sec) { m_controller->seek(sec); });
    m_controlBar->setOnSeekRelative([this](double offset) {
        double step = (offset < 0.0) ? -static_cast<double>(m_seekStepSeconds) : static_cast<double>(m_seekStepSeconds);
        m_controller->seekRelative(step);
        if (m_osdOverlay) m_osdOverlay->showSeekIcon(offset > 0.0);
    });
    m_controlBar->setOnVolume([this](double vol) {
        m_controller->setVolume(vol);
        SettingsManager::instance().setVolume(vol);
        m_controlBar->setMuted(vol <= 0.0);
    });
    m_controlBar->setOnMute([this]() {
        double curVol = m_controller->getVolume();
        if (curVol > 0.0) {
            m_lastVolumeBeforeMute = curVol;
            m_controller->setVolume(0.0);
            m_controlBar->setMuted(true);
        } else {
            m_controller->setVolume(m_lastVolumeBeforeMute > 0.0 ? m_lastVolumeBeforeMute : 100.0);
            m_controlBar->setMuted(false);
        }
    });
    m_controlBar->setOnSubtitles([this]() { openSubtitleConfigDialog(); });
    m_controlBar->setOnSpeed([this]() { m_controller->cycleSpeed(); });
    m_controlBar->setOnLoopClicked([this]() { cycleLoopMode(); });
    m_controlBar->setOnShuffleClicked([this]() { toggleShuffle(); });
    m_controlBar->setOnAutoRefreshClicked([this]() { toggleAutoRefresh(); });
    m_controlBar->setOnOpenFile([this]() { openFileDialog(); });
    m_controlBar->setOnOpenUrl([this]() { openUrlDialog(); });
    m_controlBar->setOnScreenshot([this]() { takeScreenshot(false); });
    m_controlBar->setOnEqualizer([this]() { showEqualizerDialog(); });
    m_controlBar->setOnQualityClicked([this]() { openQualityDialog(); });
    m_controlBar->setOnFullscreen([this]() { toggleFullScreen(); });
    m_controlBar->setOnTimeFormatToggled([this]() { toggleTimeFormat(); });

    // Equalizer dialog callbacks
    m_eqDialog->setOnBandGainChanged([this](int band, double gainDb) {
        m_controller->setEqualizerGain(band, gainDb);
        auto gains = SettingsManager::instance().getEqualizerGains();
        if (band >= 0 && band < static_cast<int>(gains.size())) {
            gains[band] = gainDb;
            SettingsManager::instance().setEqualizerGains(gains);
        }
    });
    m_eqDialog->setOnPreampChanged([this](double preampDb) {
        m_controller->setPreamp(preampDb);
        SettingsManager::instance().setEqPreamp(preampDb);
    });
    m_eqDialog->setOnAllChanged([this](double preampDb, const std::vector<double>& gains) {
        m_controller->setEqualizerAll(preampDb, gains);
        SettingsManager::instance().setEqPreamp(preampDb);
        SettingsManager::instance().setEqualizerGains(gains);
    });
    m_eqDialog->setOnReset([this]() {
        std::vector<double> flat(10, 0.0);
        m_controller->setEqualizerAll(0.0, flat);
        SettingsManager::instance().setEqPreamp(0.0);
        SettingsManager::instance().setEqualizerGains(flat);
    });

    // Setup MPV controller callbacks
    MpvController::Callbacks cbs;
    cbs.onPlaybackState = [this](bool isPlaying) {
        m_controlBar->setPlaybackState(isPlaying);
        if (m_isFullScreen) {
            if (!isPlaying) {
                KillTimer(m_hWnd, FULLSCREEN_AUTOHIDE_TIMER_ID);
                m_controlBar->show(true);
            } else {
                SetTimer(m_hWnd, FULLSCREEN_AUTOHIDE_TIMER_ID, 800, nullptr);
            }
        }
        if (m_osdOverlay) {
            m_osdOverlay->setPlaybackState(isPlaying);
            if (!isPlaying && m_hasMedia) {
                std::wstring wTitle = m_currentTitle.empty() ? L"Hyler" : toWideString(m_currentTitle);
                std::string infoStr = m_controller->getPlaybackInfoString();
                m_osdOverlay->setMediaTitle(wTitle, toWideString(infoStr));
                m_osdOverlay->setResolutionInfo(toWideString(m_controller->getResolutionLabel()));

                std::string shortR = m_controller->getShortResolution();
                if (m_controller->getVideoQuality() == "auto" && !shortR.empty()) {
                    m_controlBar->setQualityLabel("AUTO (" + shortR + ")");
                }
            }
        }
    };
    cbs.onPositionChanged = [this](double sec) {
        m_controlBar->setPosition(sec);
    };
    cbs.onDurationChanged = [this](double sec) {
        m_controlBar->setDuration(sec);
    };
    cbs.onVolumeChanged = [this](double vol) {
        m_controlBar->setVolume(vol);
        m_controlBar->setMuted(vol <= 0.0);
    };
    cbs.onSpeedChanged = [this](double speed) {
        m_controlBar->setSpeed(speed);
    };
    cbs.onResolutionChanged = [this](int64_t, int64_t) {
        std::string shortR = m_controller->getShortResolution();
        if (m_controller->getVideoQuality() == "auto" && !shortR.empty()) {
            m_controlBar->setQualityLabel("AUTO (" + shortR + ")");
        }
        if (!m_controller->isPlaying() && m_osdOverlay && m_hasMedia) {
            std::wstring wTitle = m_currentTitle.empty() ? L"Hyler" : toWideString(m_currentTitle);
            std::string infoStr = m_controller->getPlaybackInfoString();
            m_osdOverlay->setMediaTitle(wTitle, toWideString(infoStr));
            m_osdOverlay->setResolutionInfo(toWideString(m_controller->getResolutionLabel()));
        }
    };
    cbs.onLoadingStarted = [this]() {
        m_hasMedia = true;
        m_videoWidget->setHasMedia(true);
        SetWindowTextW(m_hWnd, L"Hyler - Loading...");
        InvalidateRect(m_hWnd, nullptr, FALSE);
    };
    cbs.onFileLoaded = [this](const std::string& title) {
        m_hasMedia = true;
        m_videoWidget->setHasMedia(true);
        m_currentTitle = title;
        m_streamRetryCount = 0;
        std::wstring wTitle = L"Hyler - " + toWideString(title);
        SetWindowTextW(m_hWnd, wTitle.c_str());
        InvalidateRect(m_hWnd, nullptr, FALSE);

        std::string media = m_controller->getCurrentMedia();
        updateWatchedFileInfo(media);
        if (!media.empty()) {
            m_playlist.updateTitle(media, title);
            saveActivePlaylist();
            if (media.find("://") != std::string::npos || media.find("www.") == 0) {
                SettingsManager::instance().updateUrlTitle(media, title);
            }
        }

        if (m_osdOverlay) {
            std::string resStr = m_controller->getResolutionLabel();
            std::string q = m_controller->getVideoQuality();
            std::string sub = "NOW PLAYING • " + (resStr.empty() ? q : resStr);
            if (m_playlist.rowCount() > 1) {
                sub += " • Track " + std::to_string(m_playlist.currentIndex() + 1) + "/" + std::to_string(m_playlist.rowCount());
            }
            m_osdOverlay->setMediaTitle(toWideString(title), toWideString(sub));
        }

        if (m_playlistSidebar && m_playlistSidebar->isVisible()) {
            m_playlistSidebar->syncFromModel(m_playlist);
        }

        if (SettingsManager::instance().getResumePlayback()) {
            double savedPos = SettingsManager::instance().getPlaybackPosition(title);
            if (savedPos > 5.0) {
                m_controller->seek(savedPos);
            }
        }
    };
    cbs.onTrackEnded = [this]() {
        if (m_loopMode == 1) return;
        if (m_playlist.rowCount() > 1) {
            std::string nextTrack = m_playlist.next(m_loopMode == 2);
            if (!nextTrack.empty()) {
                playTrack(nextTrack);
            }
        } else if (m_loopMode == 2) {
            m_controller->reloadCurrent(0.0);
        }
    };
    cbs.onPlaybackError = [this](const std::string& err) {
        std::string media = m_controller->getCurrentMedia();
        bool isUrl = !media.empty() && (media.find("://") != std::string::npos || media.find("www.") == 0);
        if (m_autoRefresh && isUrl && m_streamRetryCount < 3) {
            m_streamRetryCount++;
            SetWindowTextW(m_hWnd, L"Hyler - Auto-Refreshing Stream...");
            if (m_osdOverlay) {
                m_osdOverlay->showToast(L"STREAM INTERRUPTED", L"Auto-refreshing (" + std::to_wstring(m_streamRetryCount) + L"/3)...", Theme::NeonPink);
            }
            SetTimer(m_hWnd, STREAM_RETRY_TIMER_ID, 2000, nullptr);
            return;
        }
        m_streamRetryCount = 0;
        SetWindowTextW(m_hWnd, L"Hyler");
        std::wstring wErr = toWideString(err) + L"\n\nPlease ensure yt-dlp is available and the link is valid.";
        MessageBoxW(m_hWnd, wErr.c_str(), L"Playback Error", MB_OK | MB_ICONWARNING);
    };
    m_controller->setCallbacks(std::move(cbs));

    m_controller->initialize(m_videoWidget->getHandle(), m_hWnd);

    // Apply saved audio, equalizer, subtitle style, loop, shuffle, auto-refresh & quality
    double savedVol = sm.getVolume();
    m_controller->setVolume(savedVol);
    m_controlBar->setVolume(savedVol);

    std::string savedQuality = sm.getVideoQuality();
    m_controller->setVideoQuality(savedQuality);
    m_controlBar->setQualityLabel(savedQuality);

    m_loopMode = sm.getLoopMode();
    if (m_loopMode < 0 || m_loopMode > 2) m_loopMode = 0;
    m_controlBar->setLoopMode(m_loopMode);
    m_controller->setLoopFile(m_loopMode == 1);

    bool savedShuffle = sm.getShuffle();
    m_playlist.setShuffle(savedShuffle);
    m_controlBar->setShuffleState(savedShuffle);

    m_autoRefresh = sm.getAutoRefresh();
    m_controlBar->setAutoRefreshState(m_autoRefresh);
    if (m_autoRefresh) {
        SetTimer(m_hWnd, AUTO_REFRESH_TIMER_ID, AUTO_REFRESH_INTERVAL_MS, nullptr);
    }

    double savedPreamp = sm.getEqPreamp();
    auto savedGains = sm.getEqualizerGains();
    m_controller->setEqualizerAll(savedPreamp, savedGains);
    m_eqDialog->setPreamp(savedPreamp);
    m_eqDialog->setBandGains(savedGains);

    m_controller->setSubStyle(sm.getSubFontSize(), sm.getSubColor(), sm.getSubBgOpacity());

    m_activePlaylistName = sm.getActivePlaylistName();
    loadPlaylistByName(m_activePlaylistName);

    applyThemeEverywhere();
    m_initialized = true;

    if (!m_pendingMediaList.empty()) {
        auto list = std::move(m_pendingMediaList);
        m_pendingMediaList.clear();
        playFiles(list);
    }

    return true;
}

void MainWindow::show(int nCmdShow) {
    if (m_hWnd) {
        ShowWindow(m_hWnd, nCmdShow);
        UpdateWindow(m_hWnd);
    }
}

void MainWindow::openMedia(const std::string& pathOrUrl) {
    if (pathOrUrl.empty()) return;
    openMediaList({ pathOrUrl });
}

void MainWindow::openMediaList(const std::vector<std::string>& pathsOrUrls) {
    if (pathsOrUrls.empty()) return;
    if (m_initialized) {
        playFiles(pathsOrUrls);
    } else {
        m_pendingMediaList = pathsOrUrls;
    }
}

void MainWindow::applyThemeEverywhere() {
    if (!m_hWnd) return;
    BOOL darkMode = Theme::isLightTheme() ? FALSE : TRUE;
    DwmSetWindowAttribute(m_hWnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &darkMode, sizeof(darkMode));
    COLORREF borderCol = Theme::NeonPink;
    DwmSetWindowAttribute(m_hWnd, 34, &borderCol, sizeof(borderCol));

    if (m_controlBar) m_controlBar->refreshTheme();
    if (m_videoWidget) m_videoWidget->refreshTheme();
    if (m_playlistSidebar) m_playlistSidebar->refreshTheme();
    if (m_eqDialog) m_eqDialog->refreshTheme();
    InvalidateRect(m_hWnd, nullptr, TRUE);
}

void MainWindow::paintTitlebar(HDC hdc, int width) {
    RECT rcBar = { 0, 0, width, TITLEBAR_HEIGHT };
    HBRUSH hBg = CreateSolidBrush(Theme::BgDark);
    FillRect(hdc, &rcBar, hBg);
    DeleteObject(hBg);

    // Bottom subtle border
    HPEN hLine = CreatePen(PS_SOLID, 1, Theme::BorderSubtle);
    HPEN oP = (HPEN)SelectObject(hdc, hLine);
    MoveToEx(hdc, 0, TITLEBAR_HEIGHT - 1, nullptr);
    LineTo(hdc, width, TITLEBAR_HEIGHT - 1);
    SelectObject(hdc, oP);
    DeleteObject(hLine);

    // Brand Title + Media Name
    SetBkMode(hdc, TRANSPARENT);
    HFONT hBrand = CreateFontW(-13, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::brandFontName());
    HFONT hSub = CreateFontW(-12, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::uiFontName());

    // Draw Hyler logo icon top-left
    static HICON s_titleIcon = static_cast<HICON>(
        LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101), IMAGE_ICON, 20, 20, LR_DEFAULTCOLOR)
    );
    int brandX = 14;
    if (s_titleIcon) {
        DrawIconEx(hdc, 12, (TITLEBAR_HEIGHT - 20) / 2, s_titleIcon, 20, 20, 0, nullptr, DI_NORMAL);
        brandX = 38;
    }

    HFONT oF = (HFONT)SelectObject(hdc, hBrand);
    SetTextColor(hdc, Theme::NeonPink);
    RECT rcBrand = { brandX, 0, brandX + 68, TITLEBAR_HEIGHT };
    DrawTextW(hdc, L"HYLER", -1, &rcBrand, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    if (!m_currentTitle.empty()) {
        SelectObject(hdc, hSub);
        SetTextColor(hdc, Theme::TextSecondary);
        RECT rcTitle = { brandX + 70, 0, std::max(brandX + 90, width - 360), TITLEBAR_HEIGHT };
        std::wstring titleW = L"•  " + toWideString(m_currentTitle);
        DrawTextW(hdc, titleW.c_str(), -1, &rcTitle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    // Right titlebar controls: [BACKDROPS] [PLAYLIST] [SETTINGS] [ _ ] [ □ ] [ X ]
    int rx = width;
    auto drawSysBtn = [&](int btnId, RECT& outRc, int w, const wchar_t* label, bool isClose, bool active) {
        rx -= w;
        outRc = { rx, 0, rx + w, TITLEBAR_HEIGHT - 1 };
        bool hov = (m_hoveredTitleBtn == btnId);
        if (hov || active) {
            COLORREF fill = isClose ? Theme::StatusDanger : (active ? Theme::ButtonBgActive : Theme::PanelBgHover);
            HBRUSH hB = CreateSolidBrush(fill);
            FillRect(hdc, &outRc, hB);
            DeleteObject(hB);
        }
        SetTextColor(hdc, (hov && isClose) ? RGB(255, 255, 255) : (active ? Theme::NeonPink : Theme::TextPrimary));
        SelectObject(hdc, hSub);
        DrawTextW(hdc, label, -1, &outRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    };

    bool isMax = IsZoomed(m_hWnd) != FALSE;
    drawSysBtn(6, m_rcTitleBtnClose, 44, L"✕", true, false);
    drawSysBtn(5, m_rcTitleBtnMax, 42, isMax ? L"❐" : L"□", false, false);
    drawSysBtn(4, m_rcTitleBtnMin, 42, L"—", false, false);
    rx -= 8;
    drawSysBtn(3, m_rcTitleBtnSettings, 76, L"SETTINGS", false, false);
    drawSysBtn(2, m_rcTitleBtnPlaylist, 76, L"PLAYLIST", false, m_playlistSidebar && m_playlistSidebar->isVisible());
    drawSysBtn(1, m_rcTitleBtnBackdrops, 82, L"BACKDROP", false, false);

    SelectObject(hdc, oF);
    DeleteObject(hBrand);
    DeleteObject(hSub);
}

void MainWindow::onResize(int width, int height) {
    if (!m_videoWidget || !m_controlBar) return;
    int cbHeight = m_controlBar->getHeight();
    int topY = m_isFullScreen ? 0 : TITLEBAR_HEIGHT;
    int sidebarW = (!m_isFullScreen && m_playlistSidebar && m_playlistSidebar->isVisible())
                 ? m_playlistSidebar->getWidth() : 0;
    int vidW = std::max(100, width - sidebarW);
    int vidH = m_isFullScreen ? height : std::max(80, height - cbHeight - topY);

    if (m_isFullScreen) {
        m_videoWidget->setBounds(0, 0, width, height);
        POINT ptCb = { 0, height - cbHeight };
        ClientToScreen(m_hWnd, &ptCb);
        SetWindowPos(m_controlBar->getHandle(), HWND_TOP, ptCb.x, ptCb.y, width, cbHeight,
                     SWP_NOACTIVATE);
    } else {
        m_videoWidget->setBounds(0, topY, vidW, vidH);
        m_controlBar->setBounds(0, height - cbHeight, vidW, cbHeight);
        if (m_playlistSidebar && m_playlistSidebar->isVisible()) {
            m_playlistSidebar->setBounds(vidW, topY, sidebarW, height - topY);
        }
    }

    if (m_osdOverlay) {
        POINT pt = { 0, topY };
        ClientToScreen(m_hWnd, &pt);
        m_osdOverlay->updateBounds(pt.x, pt.y, vidW, vidH);
    }
    InvalidateRect(m_hWnd, nullptr, FALSE);
}

void MainWindow::onDropFiles(HDROP hDrop) {
    std::vector<std::string> dropped;
    wchar_t filePath[MAX_PATH];
    UINT count = DragQueryFileW(hDrop, 0xFFFFFFFF, nullptr, 0);
    dropped.reserve(count);
    for (UINT i = 0; i < count; ++i) {
        if (DragQueryFileW(hDrop, i, filePath, MAX_PATH)) {
            dropped.push_back(toUtf8String(filePath));
        }
    }
    DragFinish(hDrop);
    if (!dropped.empty()) {
        playFiles(dropped);
    }
}

void MainWindow::takeScreenshot(bool silentBurst) {
    wchar_t* picturesPath = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Pictures, 0, nullptr, &picturesPath))) {
        fs::path shotDir(picturesPath);
        CoTaskMemFree(picturesPath);
        shotDir /= "Screenshots";

        std::error_code ec;
        fs::create_directories(shotDir, ec);

        auto now = std::chrono::system_clock::now();
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
        auto in_time_t = std::chrono::system_clock::to_time_t(now);
        std::tm tmNow;
        localtime_s(&tmNow, &in_time_t);

        std::ostringstream ss;
        ss << "Screenshot_" << std::put_time(&tmNow, "%Y%m%d_%H%M%S")
           << "_" << std::setw(3) << std::setfill('0') << ms << ".png";
        std::string filename = ss.str();
        fs::path fullPath = shotDir / filename;

        m_controller->takeScreenshot(fullPath.string());

        ScreenshotRecord rec;
        rec.filename = toWideString(filename);
        rec.originalPath = fullPath.wstring();
        m_sessionScreenshots.push_back(rec);

        if (m_osdOverlay) {
            if (silentBurst) {
                m_osdOverlay->showToast(L"BURST CAPTURE", rec.filename, Theme::NeonPink);
            } else {
                m_osdOverlay->showScreenshotPrompt(rec.filename, shotDir.wstring());
            }
        }

        if (!silentBurst) {
            std::wstring newTitle = L"Hyler - Screenshot saved: " + rec.filename;
            SetWindowTextW(m_hWnd, newTitle.c_str());
            SetTimer(m_hWnd, RESET_TITLE_TIMER_ID, 3000, nullptr);
            showScreenshotPromptDialog(rec.filename, fullPath.wstring(), shotDir.wstring());
        }
    }
}

void MainWindow::quickDeleteLatestScreenshot() {
    if (m_sessionScreenshots.empty()) {
        if (m_osdOverlay) {
            m_osdOverlay->showToast(L"NO SCREENSHOTS", L"No captures in this session to delete", Theme::TextSecondary);
        }
        return;
    }

    ScreenshotRecord rec = m_sessionScreenshots.back();
    m_sessionScreenshots.pop_back();

    fs::path trashDir = fs::temp_directory_path() / L"Hyler_Trash";
    std::error_code ec;
    fs::create_directories(trashDir, ec);
    fs::path trashPath = trashDir / rec.filename;
    fs::rename(rec.originalPath, trashPath, ec);
    if (ec) {
        fs::copy_file(rec.originalPath, trashPath, fs::copy_options::overwrite_existing, ec);
        fs::remove(rec.originalPath, ec);
    }
    rec.trashPath = trashPath.wstring();
    m_sessionTrash.push_back(rec);

    if (m_osdOverlay) {
        m_osdOverlay->showToast(L"DELETED CAPTURE", rec.filename + L"  (Press Z to Undo)", Theme::StatusDanger);
    }
}

void MainWindow::quickRestoreLatestScreenshot() {
    if (m_sessionTrash.empty()) {
        if (m_osdOverlay) {
            m_osdOverlay->showToast(L"TRASH EMPTY", L"No deleted screenshots to restore", Theme::TextSecondary);
        }
        return;
    }

    ScreenshotRecord rec = m_sessionTrash.back();
    m_sessionTrash.pop_back();

    std::error_code ec;
    fs::rename(rec.trashPath, rec.originalPath, ec);
    if (ec) {
        fs::copy_file(rec.trashPath, rec.originalPath, fs::copy_options::overwrite_existing, ec);
        fs::remove(rec.trashPath, ec);
    }
    rec.trashPath.clear();
    m_sessionScreenshots.push_back(rec);

    if (m_osdOverlay) {
        m_osdOverlay->showToast(L"RESTORED CAPTURE", rec.filename, Theme::StatusSuccess);
    }
}

void MainWindow::toggleFullScreen() {
    if (!m_hWnd) return;

    if (!m_isFullScreen) {
        m_savedStyle = GetWindowLongW(m_hWnd, GWL_STYLE);
        m_savedExStyle = GetWindowLongW(m_hWnd, GWL_EXSTYLE);
        GetWindowRect(m_hWnd, &m_savedWindowRect);

        HMONITOR hMon = MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi = { sizeof(mi) };
        GetMonitorInfoW(hMon, &mi);

        SetWindowLongW(m_hWnd, GWL_STYLE, m_savedStyle & ~WS_OVERLAPPEDWINDOW);
        SetWindowPos(m_hWnd, HWND_TOP,
                     mi.rcMonitor.left, mi.rcMonitor.top,
                     mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top,
                     SWP_NOOWNERZORDER | SWP_FRAMECHANGED);

        m_isFullScreen = true;
        m_controlBar->setFullScreenState(true);
        if (m_playlistSidebar) m_playlistSidebar->show(false);
        int monW = mi.rcMonitor.right - mi.rcMonitor.left;
        int cbH = m_controlBar->getHeight();
        m_controlBar->setFloatingFullscreen(true, mi.rcMonitor.left, mi.rcMonitor.bottom - cbH, monW);
        if (m_controller && !m_controller->isPlaying()) {
            m_controlBar->show(true);
        } else {
            SetTimer(m_hWnd, FULLSCREEN_AUTOHIDE_TIMER_ID, 800, nullptr);
        }
        SetTimer(m_hWnd, FULLSCREEN_HOVER_POLL_TIMER_ID, 80, nullptr);
    } else {
        KillTimer(m_hWnd, FULLSCREEN_AUTOHIDE_TIMER_ID);
        KillTimer(m_hWnd, FULLSCREEN_HOVER_POLL_TIMER_ID);
        m_controlBar->setFloatingFullscreen(false, 0, 0, 0);
        m_controlBar->show(true);

        SetWindowLongW(m_hWnd, GWL_STYLE, m_savedStyle);
        SetWindowLongW(m_hWnd, GWL_EXSTYLE, m_savedExStyle);

        SetWindowPos(m_hWnd, nullptr,
                     m_savedWindowRect.left, m_savedWindowRect.top,
                     m_savedWindowRect.right - m_savedWindowRect.left,
                     m_savedWindowRect.bottom - m_savedWindowRect.top,
                     SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);

        m_isFullScreen = false;
        m_controlBar->setFullScreenState(false);
    }

    RECT rc;
    GetClientRect(m_hWnd, &rc);
    onResize(rc.right - rc.left, rc.bottom - rc.top);
}

void MainWindow::showEqualizerDialog() {
    if (m_eqDialog) {
        if (m_eqDialog->isVisible()) {
            m_eqDialog->hide();
        } else {
            m_eqDialog->show(m_hWnd);
        }
    }
}

void MainWindow::togglePlaylistSidebar() {
    if (!m_playlistSidebar || m_isFullScreen) return;
    bool nextVis = !m_playlistSidebar->isVisible();
    m_playlistSidebar->show(nextVis);
    if (nextVis) {
        m_playlistSidebar->syncFromModel(m_playlist);
    }
    RECT rc;
    GetClientRect(m_hWnd, &rc);
    onResize(rc.right - rc.left, rc.bottom - rc.top);
}

void MainWindow::toggleStatsOverlay() {
    m_showStats = !m_showStats;
    if (m_showStats) {
        SetTimer(m_hWnd, STATS_UPDATE_TIMER_ID, STATS_INTERVAL_MS, nullptr);
        if (m_osdOverlay && m_controller) {
            m_osdOverlay->setStatsOverlay(true, toWideString(m_controller->getDetailedStatsString()));
        }
    } else {
        KillTimer(m_hWnd, STATS_UPDATE_TIMER_ID);
        if (m_osdOverlay) {
            m_osdOverlay->setStatsOverlay(false, L"");
        }
    }
}

void MainWindow::toggleRecording() {
    if (!m_controller || !m_hasMedia) return;
    if (m_controller->isRecording()) {
        m_controller->toggleRecording("");
        if (m_osdOverlay) {
            m_osdOverlay->setRecordingIndicator(false);
            m_osdOverlay->showToast(L"RECORDING STOPPED", L"Clip saved to Videos\\HylerClips", Theme::NeonPink);
        }
        return;
    }

    wchar_t* videosPath = nullptr;
    fs::path recDir = fs::temp_directory_path();
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Videos, 0, nullptr, &videosPath))) {
        recDir = fs::path(videosPath) / "HylerClips";
        CoTaskMemFree(videosPath);
    }
    std::error_code ec;
    fs::create_directories(recDir, ec);

    auto now = std::chrono::system_clock::now();
    auto t = std::chrono::system_clock::to_time_t(now);
    std::tm tmNow;
    localtime_s(&tmNow, &t);
    std::ostringstream ss;
    ss << "Clip_" << std::put_time(&tmNow, "%Y%m%d_%H%M%S") << ".mp4";
    fs::path outPath = recDir / ss.str();

    bool active = m_controller->toggleRecording(outPath.string());
    if (m_osdOverlay) {
        m_osdOverlay->setRecordingIndicator(active);
        if (active) {
            m_osdOverlay->showToast(L"RECORDING STARTED", toWideString(ss.str()), Theme::StatusDanger);
        }
    }
}

void MainWindow::toggleTimeFormat() {
    m_timeRemainingMode = !m_timeRemainingMode;
    SettingsManager::instance().setTimeRemainingMode(m_timeRemainingMode);
    if (m_controlBar) m_controlBar->setTimeRemainingMode(m_timeRemainingMode);
}

void MainWindow::cycleLoopMode() {
    // Cycle: 0=Off -> 1=Repeat One -> 2=Repeat All -> 3=A-B Loop -> 0=Off
    if (m_loopMode == 0) {
        m_loopMode = 1;
        m_controller->clearAbLoop();
        m_controller->setLoopFile(true);
    } else if (m_loopMode == 1) {
        m_loopMode = 2;
        m_controller->setLoopFile(false);
    } else if (m_loopMode == 2) {
        if (m_hasMedia) {
            int ab = m_controller->getAbLoopState();
            if (ab == 0) {
                m_controller->setAbLoopA();
                m_loopMode = 3;
            } else {
                m_controller->clearAbLoop();
                m_loopMode = 0;
            }
        } else {
            m_loopMode = 0;
        }
    } else { // m_loopMode == 3 (A-B)
        if (m_controller->getAbLoopState() == 1) {
            m_controller->setAbLoopB();
        } else {
            m_controller->clearAbLoop();
            m_loopMode = 0;
        }
    }

    int persistedMode = (m_loopMode <= 2) ? m_loopMode : 0;
    SettingsManager::instance().setLoopMode(persistedMode);
    if (m_controlBar) m_controlBar->setLoopMode(m_loopMode);

    if (m_osdOverlay) {
        std::wstring msg = L"LOOP: OFF";
        std::wstring sub = L"Normal playback";
        if (m_loopMode == 1) { msg = L"REPEAT ONE"; sub = L"Looping current track"; }
        else if (m_loopMode == 2) { msg = L"REPEAT ALL"; sub = L"Looping playlist"; }
        else if (m_loopMode == 3) {
            if (m_controller->getAbLoopState() == 1) {
                msg = L"A-B LOOP: POINT A SET";
                sub = L"Press L again to set Point B";
            } else {
                msg = L"A-B LOOP: ACTIVE";
                sub = L"Press L again to clear A-B loop";
            }
        }
        m_osdOverlay->showToast(msg, sub, Theme::NeonPink);
    }
}

void MainWindow::toggleShuffle() {
    bool nextState = !m_playlist.isShuffled();
    m_playlist.setShuffle(nextState);
    SettingsManager::instance().setShuffle(nextState);
    if (m_controlBar) m_controlBar->setShuffleState(nextState);

    if (m_osdOverlay) {
        std::wstring title = nextState ? L"SHUFFLE: ON" : L"SHUFFLE: OFF";
        std::wstring sub = (m_playlist.rowCount() > 1)
            ? L"Playlist (" + std::to_wstring(m_playlist.rowCount()) + L" tracks)"
            : L"Applies when playing multiple files or a playlist";
        m_osdOverlay->showToast(title, sub, Theme::NeonPink);
    }
}

void MainWindow::toggleAutoRefresh() {
    m_autoRefresh = !m_autoRefresh;
    SettingsManager::instance().setAutoRefresh(m_autoRefresh);
    if (m_controlBar) m_controlBar->setAutoRefreshState(m_autoRefresh);

    if (m_autoRefresh) {
        updateWatchedFileInfo(m_controller ? m_controller->getCurrentMedia() : "");
        SetTimer(m_hWnd, AUTO_REFRESH_TIMER_ID, AUTO_REFRESH_INTERVAL_MS, nullptr);
    } else {
        KillTimer(m_hWnd, AUTO_REFRESH_TIMER_ID);
    }

    if (m_osdOverlay) {
        std::wstring title = m_autoRefresh ? L"AUTO-REFRESH: ON" : L"AUTO-REFRESH: OFF";
        std::wstring sub = m_autoRefresh
            ? L"Watches local file changes & auto-retries dropped streams"
            : L"Automatic reload disabled";
        m_osdOverlay->showToast(title, sub, Theme::NeonPink);
    }
}

void MainWindow::refreshCurrentMedia(bool preservePosition) {
    if (!m_controller) return;
    std::string media = m_controller->getCurrentMedia();
    if (media.empty()) return;

    bool isUrl = (media.find("://") != std::string::npos || media.find("www.") == 0);
    double pos = (preservePosition && !isUrl) ? m_controller->getPosition() : -1.0;
    m_controller->reloadCurrent(pos);

    if (m_osdOverlay) {
        m_osdOverlay->showToast(L"REFRESHING MEDIA", toWideString(m_currentTitle.empty() ? media : m_currentTitle), Theme::NeonPink);
    }
}

void MainWindow::playTrack(const std::string& pathOrUrl) {
    if (pathOrUrl.empty()) return;
    if (pathOrUrl.find("://") != std::string::npos || pathOrUrl.find("www.") == 0) {
        SettingsManager::instance().addUrlHistory(pathOrUrl);
    } else {
        SettingsManager::instance().addFileHistory(pathOrUrl);
    }
    updateWatchedFileInfo(pathOrUrl);
    if (m_controller) {
        m_controller->loadFile(pathOrUrl);
    }
}

void MainWindow::playFiles(const std::vector<std::string>& files) {
    if (files.empty()) return;

    if (files.size() == 1) {
        std::string lower = files[0];
        for (auto& c : lower) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        if (lower.ends_with(".m3u") || lower.ends_with(".m3u8")) {
            if (m_playlist.loadM3u(files[0])) {
                SettingsManager::instance().addFileHistory(files[0]);
                saveActivePlaylist();
                std::string firstTrack = m_playlist.currentTrack();
                if (!firstTrack.empty()) {
                    playTrack(firstTrack);
                }
                if (m_playlistSidebar && m_playlistSidebar->isVisible()) {
                    m_playlistSidebar->syncFromModel(m_playlist);
                }
                return;
            }
        }
        // Auto-detect dedicated YouTube playlist URL
        if (lower.find("youtube.com/playlist") != std::string::npos ||
            (lower.find("youtu") != std::string::npos && lower.find("list=") != std::string::npos && lower.find("watch?v=") == std::string::npos)) {
            startYouTubePlaylistImport(files[0], m_activePlaylistName);
            return;
        }
    }

    auto urlHistory = SettingsManager::instance().getUrlHistoryItems();
    std::vector<PlaylistItem> items;
    items.reserve(files.size());
    for (const auto& f : files) {
        std::string title;
        if (f.find("://") != std::string::npos || f.rfind("www.", 0) == 0) {
            SettingsManager::instance().addUrlHistory(f);
            for (const auto& h : urlHistory) {
                if (h.url == f && !h.title.empty() && h.title != f) {
                    title = h.title;
                    break;
                }
            }
        } else {
            SettingsManager::instance().addFileHistory(f);
        }
        items.push_back({f, title});
    }

    m_playlist.setPlaylistItems(items, 0);
    saveActivePlaylist();
    std::string first = m_playlist.currentTrack();
    if (!first.empty()) {
        updateWatchedFileInfo(first);
        if (m_controller) m_controller->loadFile(first);
    }
    if (m_playlistSidebar && m_playlistSidebar->isVisible()) {
        m_playlistSidebar->syncFromModel(m_playlist);
    }
}

void MainWindow::playNextTrack() {
    if (m_playlist.rowCount() <= 1) return;
    std::string next = m_playlist.next(m_loopMode == 2);
    if (!next.empty()) {
        playTrack(next);
        if (m_playlistSidebar && m_playlistSidebar->isVisible()) {
            m_playlistSidebar->syncFromModel(m_playlist);
        }
    }
}

void MainWindow::playPreviousTrack() {
    if (m_playlist.rowCount() <= 1) return;
    std::string prev = m_playlist.previous(m_loopMode == 2);
    if (!prev.empty()) {
        playTrack(prev);
        if (m_playlistSidebar && m_playlistSidebar->isVisible()) {
            m_playlistSidebar->syncFromModel(m_playlist);
        }
    }
}

void MainWindow::updateWatchedFileInfo(const std::string& path) {
    m_hasWatchedFile = false;
    if (path.empty() || path.find("://") != std::string::npos || path.find("www.") == 0) {
        return;
    }
    std::error_code ec;
    fs::path p = fs::u8path(path);
    if (fs::exists(p, ec) && fs::is_regular_file(p, ec)) {
        m_watchedFileTime = fs::last_write_time(p, ec);
        m_watchedFileSize = fs::file_size(p, ec);
        if (!ec) {
            m_hasWatchedFile = true;
        }
    }
}

void MainWindow::checkAutoRefresh() {
    if (!m_autoRefresh || !m_controller) return;
    std::string media = m_controller->getCurrentMedia();
    if (media.empty() || media.find("://") != std::string::npos || media.find("www.") == 0) {
        return;
    }
    std::error_code ec;
    fs::path p = fs::u8path(media);
    if (!fs::exists(p, ec) || !fs::is_regular_file(p, ec)) return;

    auto newTime = fs::last_write_time(p, ec);
    auto newSize = fs::file_size(p, ec);
    if (ec) return;

    if (!m_hasWatchedFile) {
        m_watchedFileTime = newTime;
        m_watchedFileSize = newSize;
        m_hasWatchedFile = true;
        return;
    }

    if (newTime != m_watchedFileTime || newSize != m_watchedFileSize) {
        m_watchedFileTime = newTime;
        m_watchedFileSize = newSize;
        refreshCurrentMedia(true);
    }
}

void MainWindow::saveActivePlaylist() {
    if (m_activePlaylistName.empty()) m_activePlaylistName = "Default";
    std::string path = SettingsManager::instance().getPlaylistFilePath(m_activePlaylistName);
    m_playlist.saveM3u(path);
}

void MainWindow::loadPlaylistByName(const std::string& name) {
    m_activePlaylistName = name.empty() ? "Default" : name;
    SettingsManager::instance().setActivePlaylistName(m_activePlaylistName);
    std::string path = SettingsManager::instance().getPlaylistFilePath(m_activePlaylistName);
    if (!m_playlist.loadM3u(path)) {
        m_playlist.clear();
        m_playlist.saveM3u(path);
    }
    if (m_playlistSidebar) {
        m_playlistSidebar->setPlaylistNames(SettingsManager::instance().listPlaylists(), m_activePlaylistName);
        m_playlistSidebar->syncFromModel(m_playlist);
    }
}

void MainWindow::deleteActivePlaylist() {
    if (m_activePlaylistName == "Default") {
        m_playlist.clear();
        saveActivePlaylist();
        if (m_playlistSidebar) m_playlistSidebar->syncFromModel(m_playlist);
        return;
    }
    std::string path = SettingsManager::instance().getPlaylistFilePath(m_activePlaylistName);
    std::error_code ec;
    fs::remove(fs::u8path(path), ec);
    loadPlaylistByName("Default");
}

void MainWindow::startYouTubePlaylistImport(const std::string& url, const std::string& targetPlaylistName) {
    if (url.empty()) return;
    if (m_osdOverlay) {
        m_osdOverlay->showToast(L"IMPORTING PLAYLIST", L"Fetching video titles from YouTube...", Theme::NeonPink);
    }

    HWND hTargetWnd = m_hWnd;
    std::string targetName = targetPlaylistName.empty() ? m_activePlaylistName : targetPlaylistName;

    std::thread([hTargetWnd, url, targetName]() {
        // Locate yt-dlp.exe next to Hyler.exe
        wchar_t exeBuf[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exeBuf, MAX_PATH);
        fs::path ytdlpPath = fs::path(exeBuf).parent_path() / L"yt-dlp.exe";

        std::wstring cmd = L"\"" + ytdlpPath.wstring() +
                           L"\" --flat-playlist --no-warnings --print \"%(title)s\t%(webpage_url)s\" \"" +
                           toWideString(url) + L"\"";

        SECURITY_ATTRIBUTES sa = { sizeof(sa), nullptr, TRUE };
        HANDLE hRead = nullptr, hWrite = nullptr;
        CreatePipe(&hRead, &hWrite, &sa, 0);
        SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

        STARTUPINFOW si = { sizeof(si) };
        si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
        si.hStdOutput = hWrite;
        si.hStdError = hWrite;
        si.wShowWindow = SW_HIDE;

        PROCESS_INFORMATION pi = {};
        std::string output;
        if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            CloseHandle(hWrite);
            char buf[4096];
            DWORD bytesRead = 0;
            while (ReadFile(hRead, buf, sizeof(buf), &bytesRead, nullptr) && bytesRead > 0) {
                output.append(buf, bytesRead);
            }
            WaitForSingleObject(pi.hProcess, 15000);
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
        } else {
            CloseHandle(hWrite);
        }
        CloseHandle(hRead);

        auto* res = new ImportedYtPlaylist();
        res->targetName = targetName;
        std::istringstream iss(output);
        std::string line;
        while (std::getline(iss, line)) {
            while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
            size_t tab = line.find('\t');
            if (tab != std::string::npos) {
                std::string title = line.substr(0, tab);
                std::string link = line.substr(tab + 1);
                if (!link.empty() && link.find("http") == 0) {
                    res->items.push_back({link, title});
                }
            }
        }
        if (!PostMessageW(hTargetWnd, WM_YT_PLAYLIST_READY, 0, reinterpret_cast<LPARAM>(res))) {
            delete res;
        }
    }).detach();
}

bool MainWindow::dismissActiveModalOrSelector() {
    if (m_hActiveModal && IsWindow(m_hActiveModal)) {
        DestroyWindow(m_hActiveModal);
        m_hActiveModal = nullptr;
        return true;
    }
    if (m_hScreenshotPrompt && IsWindow(m_hScreenshotPrompt)) {
        DestroyWindow(m_hScreenshotPrompt);
        m_hScreenshotPrompt = nullptr;
        return true;
    }
    if (m_eqDialog && m_eqDialog->isVisible()) {
        m_eqDialog->hide();
        return true;
    }
    return false;
}

LRESULT CALLBACK MainWindow::WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    MainWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<MainWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hWnd, GWLP_USERDATA));
    }

    if (!self) {
        return DefWindowProcW(hWnd, msg, wParam, lParam);
    }

    switch (msg) {
        case WM_NCCALCSIZE: {
            if (wParam == TRUE) {
                auto* params = reinterpret_cast<NCCALCSIZE_PARAMS*>(lParam);
                if (IsZoomed(hWnd) && !self->m_isFullScreen) {
                    int border = GetSystemMetrics(SM_CXSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
                    params->rgrc[0].left += border;
                    params->rgrc[0].top += border;
                    params->rgrc[0].right -= border;
                    params->rgrc[0].bottom -= border;
                }
                return 0;
            }
            break;
        }

        case WM_NCHITTEST: {
            if (self->m_isFullScreen) return HTCLIENT;
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ScreenToClient(hWnd, &pt);
            RECT rc;
            GetClientRect(hWnd, &rc);
            int w = rc.right - rc.left;
            int h = rc.bottom - rc.top;
            const int grip = 6;

            if (!IsZoomed(hWnd)) {
                bool left = pt.x < grip;
                bool right = pt.x >= w - grip;
                bool top = pt.y < grip;
                bool bottom = pt.y >= h - grip;
                if (top && left) return HTTOPLEFT;
                if (top && right) return HTTOPRIGHT;
                if (bottom && left) return HTBOTTOMLEFT;
                if (bottom && right) return HTBOTTOMRIGHT;
                if (left) return HTLEFT;
                if (right) return HTRIGHT;
                if (top) return HTTOP;
                if (bottom) return HTBOTTOM;
            }

            if (pt.y < TITLEBAR_HEIGHT) {
                auto inRect = [&](const RECT& r) {
                    return pt.x >= r.left && pt.x < r.right && pt.y >= r.top && pt.y < r.bottom;
                };
                if (inRect(self->m_rcTitleBtnBackdrops) || inRect(self->m_rcTitleBtnPlaylist) ||
                    inRect(self->m_rcTitleBtnSettings) || inRect(self->m_rcTitleBtnMin) ||
                    inRect(self->m_rcTitleBtnMax) || inRect(self->m_rcTitleBtnClose)) {
                    return HTCLIENT;
                }
                return HTCAPTION;
            }
            return HTCLIENT;
        }

        case WM_MOUSEMOVE: {
            if (!self->m_isFullScreen) {
                POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
                int newHov = 0;
                if (pt.y < TITLEBAR_HEIGHT) {
                    auto inRect = [&](const RECT& r) {
                        return pt.x >= r.left && pt.x < r.right && pt.y >= r.top && pt.y < r.bottom;
                    };
                    if (inRect(self->m_rcTitleBtnBackdrops)) newHov = 1;
                    else if (inRect(self->m_rcTitleBtnPlaylist)) newHov = 2;
                    else if (inRect(self->m_rcTitleBtnSettings)) newHov = 3;
                    else if (inRect(self->m_rcTitleBtnMin)) newHov = 4;
                    else if (inRect(self->m_rcTitleBtnMax)) newHov = 5;
                    else if (inRect(self->m_rcTitleBtnClose)) newHov = 6;
                }
                if (newHov != self->m_hoveredTitleBtn) {
                    self->m_hoveredTitleBtn = newHov;
                    RECT rcTB = { 0, 0, 4096, TITLEBAR_HEIGHT };
                    InvalidateRect(hWnd, &rcTB, FALSE);
                }
            }
            break;
        }

        case WM_LBUTTONUP: {
            if (!self->m_isFullScreen) {
                POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
                if (pt.y < TITLEBAR_HEIGHT) {
                    auto inRect = [&](const RECT& r) {
                        return pt.x >= r.left && pt.x < r.right && pt.y >= r.top && pt.y < r.bottom;
                    };
                    if (inRect(self->m_rcTitleBtnBackdrops)) { self->openBackdropGalleryDialog(); return 0; }
                    if (inRect(self->m_rcTitleBtnPlaylist)) { self->togglePlaylistSidebar(); return 0; }
                    if (inRect(self->m_rcTitleBtnSettings)) { self->openSettingsDialog(); return 0; }
                    if (inRect(self->m_rcTitleBtnMin)) { ShowWindow(hWnd, SW_MINIMIZE); return 0; }
                    if (inRect(self->m_rcTitleBtnMax)) {
                        ShowWindow(hWnd, IsZoomed(hWnd) ? SW_RESTORE : SW_MAXIMIZE);
                        return 0;
                    }
                    if (inRect(self->m_rcTitleBtnClose)) { PostMessageW(hWnd, WM_CLOSE, 0, 0); return 0; }
                }
            }
            break;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            if (!self->m_isFullScreen) {
                RECT rc;
                GetClientRect(hWnd, &rc);
                self->paintTitlebar(hdc, rc.right - rc.left);
            }
            EndPaint(hWnd, &ps);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_COPYDATA: {
            auto* cds = reinterpret_cast<COPYDATASTRUCT*>(lParam);
            if (cds && cds->dwData == 0x48594C52 && cds->lpData && cds->cbData > 1) {
                std::string raw(static_cast<const char*>(cds->lpData), cds->cbData - 1);
                std::vector<std::string> items;
                std::istringstream iss(raw);
                std::string line;
                while (std::getline(iss, line)) {
                    if (!line.empty()) items.push_back(line);
                }
                if (!items.empty()) {
                    self->openMediaList(items);
                }
                return TRUE;
            }
            break;
        }

        case WM_MPV_WAKEUP:
            self->m_controller->processMpvEvents();
            return 0;

        case WM_YT_PLAYLIST_READY: {
            auto* res = reinterpret_cast<ImportedYtPlaylist*>(lParam);
            if (res) {
                if (!res->items.empty()) {
                    for (const auto& it : res->items) {
                        SettingsManager::instance().addUrlHistory(it.filePath, it.title);
                    }
                    self->m_activePlaylistName = res->targetName.empty() ? self->m_activePlaylistName : res->targetName;
                    SettingsManager::instance().setActivePlaylistName(self->m_activePlaylistName);
                    self->m_playlist.setPlaylistItems(res->items, 0);
                    self->saveActivePlaylist();
                    if (self->m_playlistSidebar) {
                        self->m_playlistSidebar->setPlaylistNames(SettingsManager::instance().listPlaylists(), self->m_activePlaylistName);
                        self->m_playlistSidebar->syncFromModel(self->m_playlist);
                        if (!self->m_isFullScreen && !self->m_playlistSidebar->isVisible()) {
                            self->togglePlaylistSidebar();
                        }
                    }
                    std::string first = self->m_playlist.currentTrack();
                    if (!first.empty()) self->playTrack(first);
                    if (self->m_osdOverlay) {
                        self->m_osdOverlay->showToast(
                            L"YOUTUBE PLAYLIST IMPORTED",
                            L"Loaded " + std::to_wstring(res->items.size()) + L" videos",
                            Theme::StatusSuccess
                        );
                    }
                } else if (self->m_osdOverlay) {
                    self->m_osdOverlay->showToast(L"IMPORT FAILED", L"Could not extract playlist items", Theme::StatusDanger);
                }
                delete res;
            }
            return 0;
        }

        case WM_MOVE:
        case WM_WINDOWPOSCHANGED: {
            if (self && self->m_osdOverlay && self->m_videoWidget) {
                RECT rc;
                GetClientRect(self->m_hWnd, &rc);
                int w = rc.right - rc.left;
                int h = rc.bottom - rc.top;
                int cbH = self->m_controlBar ? self->m_controlBar->getHeight() : 84;
                int topY = self->m_isFullScreen ? 0 : TITLEBAR_HEIGHT;
                int sidebarW = (!self->m_isFullScreen && self->m_playlistSidebar && self->m_playlistSidebar->isVisible())
                             ? self->m_playlistSidebar->getWidth() : 0;
                int vidW = std::max(100, w - sidebarW);
                int vidH = self->m_isFullScreen ? h : std::max(80, h - cbH - topY);
                POINT pt = { 0, topY };
                ClientToScreen(self->m_hWnd, &pt);
                self->m_osdOverlay->updateBounds(pt.x, pt.y, vidW, vidH);
            }
            break;
        }

        case WM_SIZE: {
            self->onResize(LOWORD(lParam), HIWORD(lParam));
            return 0;
        }

        case WM_DROPFILES: {
            self->onDropFiles(reinterpret_cast<HDROP>(wParam));
            return 0;
        }

        case WM_KEYDOWN: {
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;

            if (ctrl) {
                switch (wParam) {
                    case 'O':
                        if (shift) self->openMultipleFilesDirect();
                        else self->openFileDialog();
                        return 0;
                    case 'F':
                        self->openFolderDialog();
                        return 0;
                    case 'N':
                        self->openUrlDialog();
                        return 0;
                    case 'L':
                        self->togglePlaylistSidebar();
                        return 0;
                    case 'D':
                        self->openScreenshotSelector(false);
                        return 0;
                    case 'Z':
                        self->openScreenshotSelector(true);
                        return 0;
                    case 'S':
                        self->toggleRecording();
                        return 0;
                    case VK_OEM_COMMA: // Ctrl + ,
                        self->openSettingsDialog();
                        return 0;
                    case 'Q':
                        PostMessageW(hWnd, WM_CLOSE, 0, 0);
                        return 0;
                }
            }

            switch (wParam) {
                case VK_SPACE:
                case 'K':
                    self->m_controller->togglePlayPause();
                    return 0;
                case 'F':
                case VK_F11:
                    self->toggleFullScreen();
                    return 0;
                case VK_ESCAPE:
                    if (self->dismissActiveModalOrSelector()) return 0;
                    if (self->m_isFullScreen) self->toggleFullScreen();
                    return 0;
                case 'S':
                    if (!self->m_burstKeyDown) {
                        self->m_burstKeyDown = true;
                        self->takeScreenshot(false);
                        SetTimer(hWnd, BURST_CAPTURE_TIMER_ID, 380, nullptr);
                    }
                    return 0;
                case 'D':
                    self->quickDeleteLatestScreenshot();
                    return 0;
                case 'Z':
                    self->quickRestoreLatestScreenshot();
                    return 0;
                case 'A': {
                    self->m_controller->cycleAudioTrack();
                    if (self->m_osdOverlay) {
                        self->m_osdOverlay->showToast(L"AUDIO TRACK", toWideString(self->m_controller->getAudioTrackInfo()), Theme::NeonPink);
                    }
                    return 0;
                }
                case 'C':
                    self->openSubtitleConfigDialog();
                    return 0;
                case 'G': {
                    self->m_controller->adjustSubDelay(-0.1);
                    if (self->m_osdOverlay) {
                        std::wostringstream ss;
                        ss << std::fixed << std::setprecision(1) << self->m_controller->getSubDelay() << L"s";
                        self->m_osdOverlay->showToast(L"SUBTITLE SYNC", L"Delay: " + ss.str() + L" (-100ms)", Theme::NeonPink);
                    }
                    return 0;
                }
                case 'H': {
                    self->m_controller->adjustSubDelay(0.1);
                    if (self->m_osdOverlay) {
                        std::wostringstream ss;
                        ss << std::fixed << std::setprecision(1) << self->m_controller->getSubDelay() << L"s";
                        self->m_osdOverlay->showToast(L"SUBTITLE SYNC", L"Delay: " + ss.str() + L" (+100ms)", Theme::NeonPink);
                    }
                    return 0;
                }
                case 'E':
                    self->showEqualizerDialog();
                    return 0;
                case 'I':
                    self->toggleStatsOverlay();
                    return 0;
                case 'L':
                    self->cycleLoopMode();
                    return 0;
                case 'T':
                    self->toggleTimeFormat();
                    return 0;
                case 'R':
                case VK_F5:
                    self->refreshCurrentMedia(true);
                    return 0;
                case 'N':
                case VK_NEXT:
                    self->playNextTrack();
                    return 0;
                case 'P':
                case VK_PRIOR:
                    self->playPreviousTrack();
                    return 0;
                case VK_OEM_PERIOD: // '.'
                    self->m_controller->frameStepForward();
                    return 0;
                case VK_OEM_COMMA: // ','
                    self->m_controller->frameStepBackward();
                    return 0;
                case VK_OEM_4: // '['
                    self->m_controller->adjustSpeed(-0.25);
                    return 0;
                case VK_OEM_6: // ']'
                    self->m_controller->adjustSpeed(0.25);
                    return 0;
                case VK_LEFT: {
                    double step = -static_cast<double>(self->m_seekStepSeconds);
                    self->m_controller->seekRelative(step);
                    if (self->m_osdOverlay) self->m_osdOverlay->showSeekIcon(false);
                    return 0;
                }
                case VK_RIGHT: {
                    double step = static_cast<double>(self->m_seekStepSeconds);
                    self->m_controller->seekRelative(step);
                    if (self->m_osdOverlay) self->m_osdOverlay->showSeekIcon(true);
                    return 0;
                }
                case VK_UP:
                    self->m_controller->changeVolumeRelative(5.0);
                    return 0;
                case VK_DOWN:
                    self->m_controller->changeVolumeRelative(-5.0);
                    return 0;
                case 'M': {
                    double curVol = self->m_controller->getVolume();
                    if (curVol > 0.0) {
                        self->m_lastVolumeBeforeMute = curVol;
                        self->m_controller->setVolume(0.0);
                    } else {
                        self->m_controller->setVolume(self->m_lastVolumeBeforeMute);
                    }
                    return 0;
                }
                default:
                    if (wParam >= '0' && wParam <= '9') {
                        int pct = static_cast<int>(wParam - '0') * 10;
                        self->m_controller->seekPercent(pct);
                        return 0;
                    }
                    break;
            }
            break;
        }

        case WM_KEYUP: {
            if (wParam == 'S' && self->m_burstKeyDown) {
                self->m_burstKeyDown = false;
                KillTimer(hWnd, BURST_CAPTURE_TIMER_ID);
                return 0;
            }
            break;
        }

        case WM_TIMER: {
            if (wParam == RESET_TITLE_TIMER_ID) {
                KillTimer(hWnd, RESET_TITLE_TIMER_ID);
                std::wstring title = self->m_currentTitle.empty() ? L"Hyler"
                    : L"Hyler - " + toWideString(self->m_currentTitle);
                SetWindowTextW(hWnd, title.c_str());
                return 0;
            } else if (wParam == FULLSCREEN_AUTOHIDE_TIMER_ID) {
                KillTimer(hWnd, FULLSCREEN_AUTOHIDE_TIMER_ID);
                if (self->m_isFullScreen) {
                    bool isPaused = self->m_controller && !self->m_controller->isPlaying();
                    POINT pt;
                    GetCursorPos(&pt);
                    ScreenToClient(hWnd, &pt);
                    RECT rc;
                    GetClientRect(hWnd, &rc);
                    int cbH = self->m_controlBar ? self->m_controlBar->getHeight() : 84;
                    bool inBottomZone = (pt.y >= rc.bottom - cbH - 12 && pt.y <= rc.bottom + 4 &&
                                         pt.x >= 0 && pt.x <= rc.right);
                    if (isPaused || inBottomZone) {
                        if (self->m_controlBar && !IsWindowVisible(self->m_controlBar->getHandle())) {
                            self->m_controlBar->show(true);
                        }
                    } else if (self->m_controlBar) {
                        self->m_controlBar->show(false);
                    }
                }
                return 0;
            } else if (wParam == FULLSCREEN_HOVER_POLL_TIMER_ID) {
                static bool s_wasInActiveZone = false;
                if (self->m_isFullScreen && self->m_controlBar) {
                    bool isPaused = self->m_controller && !self->m_controller->isPlaying();
                    POINT pt;
                    GetCursorPos(&pt);
                    ScreenToClient(hWnd, &pt);
                    RECT rc;
                    GetClientRect(hWnd, &rc);
                    int cbH = self->m_controlBar->getHeight();
                    bool inBottomZone = (pt.y >= rc.bottom - cbH - 12 && pt.y <= rc.bottom + 4 &&
                                         pt.x >= 0 && pt.x <= rc.right);

                    if (isPaused || inBottomZone) {
                        s_wasInActiveZone = true;
                        KillTimer(hWnd, FULLSCREEN_AUTOHIDE_TIMER_ID);
                        if (!IsWindowVisible(self->m_controlBar->getHandle())) {
                            self->m_controlBar->show(true);
                        }
                    } else if (IsWindowVisible(self->m_controlBar->getHandle()) && s_wasInActiveZone) {
                        s_wasInActiveZone = false;
                        SetTimer(hWnd, FULLSCREEN_AUTOHIDE_TIMER_ID, 600, nullptr);
                    }
                } else {
                    s_wasInActiveZone = false;
                }
                return 0;
            } else if (wParam == AUTO_REFRESH_TIMER_ID) {
                self->checkAutoRefresh();
                return 0;
            } else if (wParam == STREAM_RETRY_TIMER_ID) {
                KillTimer(hWnd, STREAM_RETRY_TIMER_ID);
                self->refreshCurrentMedia(false);
                return 0;
            } else if (wParam == BURST_CAPTURE_TIMER_ID) {
                if (self->m_burstKeyDown) {
                    SetTimer(hWnd, BURST_CAPTURE_TIMER_ID, BURST_INTERVAL_MS, nullptr);
                    self->takeScreenshot(true);
                } else {
                    KillTimer(hWnd, BURST_CAPTURE_TIMER_ID);
                }
                return 0;
            } else if (wParam == STATS_UPDATE_TIMER_ID) {
                if (self->m_showStats && self->m_osdOverlay && self->m_controller) {
                    self->m_osdOverlay->setStatsOverlay(true, toWideString(self->m_controller->getDetailedStatsString()));
                }
                return 0;
            }
            break;
        }

        case WM_CLOSE: {
            if (!self->m_currentTitle.empty()) {
                double pos = self->m_controller->getPosition();
                SettingsManager::instance().savePlaybackPosition(self->m_currentTitle, pos);
            }
            DestroyWindow(hWnd);
            return 0;
        }

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcW(hWnd, msg, wParam, lParam);
}
