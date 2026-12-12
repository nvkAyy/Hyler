#include "ui/ControlBar.hpp"
#include "ui/Theme.hpp"
#include <iomanip>
#include <sstream>

namespace {
constexpr const wchar_t* CONTROL_BAR_CLASS = L"Hyler_ControlBar";

void DrawSolidRoundRect(HDC hdc, const RECT& rc, int cornerRadius, COLORREF fillColor, COLORREF borderColor, int borderWidth = 1) {
    HPEN hPen = (borderWidth > 0) ? CreatePen(PS_SOLID, borderWidth, borderColor) : (HPEN)GetStockObject(NULL_PEN);
    HBRUSH hBrush = CreateSolidBrush(fillColor);

    HPEN oldPen = (HPEN)SelectObject(hdc, hPen);
    HBRUSH oldBrush = (HBRUSH)SelectObject(hdc, hBrush);

    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, cornerRadius, cornerRadius);

    SelectObject(hdc, oldPen);
    SelectObject(hdc, oldBrush);
    if (borderWidth > 0) DeleteObject(hPen);
    DeleteObject(hBrush);
}

bool PtInRect(const RECT& rc, int x, int y) {
    return x >= rc.left && x <= rc.right && y >= rc.top && y <= rc.bottom;
}
} // namespace

ControlBar::ControlBar() = default;

ControlBar::~ControlBar() {
    if (m_hFontNormal) DeleteObject(m_hFontNormal);
    if (m_hFontBold) DeleteObject(m_hFontBold);
    if (m_hFontSmall) DeleteObject(m_hFontSmall);
    if (m_hWnd) {
        DestroyWindow(m_hWnd);
        m_hWnd = nullptr;
    }
}

bool ControlBar::create(HWND parentHwnd, int x, int y, int width, int height) {
    m_parentHwnd = parentHwnd;

    static bool classRegistered = false;
    if (!classRegistered) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(WNDCLASSEXW);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = ControlBar::WndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.hbrBackground = nullptr; // Handled in WM_ERASEBKGND / WM_PAINT
        wc.lpszClassName = CONTROL_BAR_CLASS;
        if (!RegisterClassExW(&wc)) {
            return false;
        }
        classRegistered = true;
    }

    m_hWnd = CreateWindowExW(
        0,
        CONTROL_BAR_CLASS,
        L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        x, y, width, height,
        parentHwnd,
        nullptr,
        GetModuleHandleW(nullptr),
        this
    );

    if (!m_hWnd) return false;

    // Clean, crisp cyber typography
    m_hFontNormal = CreateFontW(
        -12, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
    );

    m_hFontBold = CreateFontW(
        -12, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
    );

    m_hFontSmall = CreateFontW(
        -10, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
    );

    return true;
}

void ControlBar::setBounds(int x, int y, int width, int height) {
    if (m_hWnd) {
        SetWindowPos(m_hWnd, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}

void ControlBar::setFloatingFullscreen(bool floating, int screenX, int screenY, int width) {
    if (!m_hWnd) return;
    int h = getHeight();
    if (floating) {
        SetParent(m_hWnd, nullptr);
        LONG_PTR style = GetWindowLongPtrW(m_hWnd, GWL_STYLE);
        style &= ~(WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS);
        style |= WS_POPUP;
        SetWindowLongPtrW(m_hWnd, GWL_STYLE, style);

        LONG_PTR exStyle = GetWindowLongPtrW(m_hWnd, GWL_EXSTYLE);
        exStyle |= (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE);
        SetWindowLongPtrW(m_hWnd, GWL_EXSTYLE, exStyle);
        SetWindowLongPtrW(m_hWnd, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(m_parentHwnd));

        SetWindowPos(m_hWnd, HWND_TOP, screenX, screenY, width, h,
                     SWP_FRAMECHANGED | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    } else {
        LONG_PTR style = GetWindowLongPtrW(m_hWnd, GWL_STYLE);
        style &= ~WS_POPUP;
        style |= (WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS);
        SetWindowLongPtrW(m_hWnd, GWL_STYLE, style);

        LONG_PTR exStyle = GetWindowLongPtrW(m_hWnd, GWL_EXSTYLE);
        exStyle &= ~(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE);
        SetWindowLongPtrW(m_hWnd, GWL_EXSTYLE, exStyle);
        SetParent(m_hWnd, m_parentHwnd);
        ShowWindow(m_hWnd, SW_SHOW);
    }
    InvalidateRect(m_hWnd, nullptr, FALSE);
}

void ControlBar::show(bool visible) {
    if (m_hWnd) {
        if (visible) {
            SetWindowPos(m_hWnd, HWND_TOP, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
            InvalidateRect(m_hWnd, nullptr, FALSE);
        } else {
            ShowWindow(m_hWnd, SW_HIDE);
        }
    }
}

void ControlBar::setPlaybackState(bool isPlaying) {
    m_isPlaying = isPlaying;
    if (m_hWnd) InvalidateRect(m_hWnd, nullptr, FALSE);
}

void ControlBar::setDuration(double durationSeconds) {
    m_currentDuration = durationSeconds;
    if (m_hWnd) InvalidateRect(m_hWnd, nullptr, FALSE);
}

void ControlBar::setPosition(double positionSeconds) {
    m_currentPosition = positionSeconds;
    if (!m_userIsSeeking && m_hWnd) {
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}

void ControlBar::setVolume(double volume) {
    m_volume = volume;
    if (m_hWnd) InvalidateRect(m_hWnd, nullptr, FALSE);
}

void ControlBar::setSpeed(double speed) {
    std::wostringstream ss;
    ss << std::fixed << std::setprecision(speed == static_cast<int>(speed) ? 1 : 2) << speed << L"x";
    m_speedText = ss.str();
    if (m_hWnd) InvalidateRect(m_hWnd, nullptr, FALSE);
}

void ControlBar::setMuted(bool muted) {
    m_isMuted = muted;
    if (m_hWnd) InvalidateRect(m_hWnd, nullptr, FALSE);
}

void ControlBar::setFullScreenState(bool isFullScreen) {
    m_isFullScreen = isFullScreen;
    if (m_hWnd) InvalidateRect(m_hWnd, nullptr, FALSE);
}

void ControlBar::setQualityLabel(const std::string& label) {
    std::wstring wLabel(label.begin(), label.end());
    for (auto& c : wLabel) c = towupper(c);
    m_qualityText = wLabel;
    if (m_hWnd) InvalidateRect(m_hWnd, nullptr, FALSE);
}

void ControlBar::setLoopMode(int mode) {
    m_loopMode = mode;
    if (m_hWnd) InvalidateRect(m_hWnd, nullptr, FALSE);
}

void ControlBar::setShuffleState(bool enabled) {
    m_isShuffled = enabled;
    if (m_hWnd) InvalidateRect(m_hWnd, nullptr, FALSE);
}

void ControlBar::setAutoRefreshState(bool enabled) {
    m_isAutoRefresh = enabled;
    if (m_hWnd) InvalidateRect(m_hWnd, nullptr, FALSE);
}

void ControlBar::setTimeRemainingMode(bool remaining) {
    m_timeRemainingMode = remaining;
    if (m_hWnd) InvalidateRect(m_hWnd, nullptr, FALSE);
}

void ControlBar::refreshTheme() {
    if (m_hFontNormal) DeleteObject(m_hFontNormal);
    if (m_hFontBold) DeleteObject(m_hFontBold);
    if (m_hFontSmall) DeleteObject(m_hFontSmall);

    m_hFontNormal = CreateFontW(-12, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::uiFontName());
    m_hFontBold = CreateFontW(-12, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::uiFontName());
    m_hFontSmall = CreateFontW(-10, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::uiFontName());

    if (m_hWnd) InvalidateRect(m_hWnd, nullptr, FALSE);
}

std::wstring ControlBar::formatTime(double seconds) {
    if (seconds < 0.0) seconds = 0.0;
    int totalSec = static_cast<int>(seconds);
    int m = totalSec / 60;
    int s = totalSec % 60;
    int h = m / 60;
    m %= 60;

    std::wostringstream ss;
    if (h > 0) {
        ss << std::setfill(L'0') << std::setw(2) << h << L":";
    }
    ss << std::setfill(L'0') << std::setw(2) << m << L":"
       << std::setfill(L'0') << std::setw(2) << s;
    return ss.str();
}

void ControlBar::paint(HDC hdc, int width, int height) {
    // 1. Overall Dark Background (letterbox area behind floating island)
    RECT rcFull = {0, 0, width, height};
    HBRUSH hBrDark = CreateSolidBrush(Theme::BgDark);
    FillRect(hdc, &rcFull, hBrDark);
    DeleteObject(hBrDark);

    // 2. Floating Island Card Container (matching reference UI)
    int cardMargin = (width > 820) ? 24 : 8;
    RECT rcPanel = { cardMargin, 4, width - cardMargin, height - 6 };
    DrawSolidRoundRect(hdc, rcPanel, 16, Theme::PanelBg, Theme::BorderNormal, 1);

    // Subtle top accent line (solid neon pink)
    HPEN hPinkPen = CreatePen(PS_SOLID, 1, Theme::NeonPink);
    HPEN oldPen = (HPEN)SelectObject(hdc, hPinkPen);
    MoveToEx(hdc, rcPanel.left + 24, rcPanel.top, nullptr);
    LineTo(hdc, rcPanel.right - 24, rcPanel.top);
    SelectObject(hdc, oldPen);
    DeleteObject(hPinkPen);

    // 3. Seek Bar Section (Top of card, full-width)
    int seekPad = rcPanel.left + 18;
    int seekRight = rcPanel.right - 18;
    int seekY = rcPanel.top + 13;
    int seekH = m_seekHovered ? 6 : 4;
    m_rcSeekTrack = { seekPad, seekY - 4, seekRight, seekY + seekH + 4 };
    RECT rcSeekActual = { seekPad, seekY, seekRight, seekY + seekH };

    // Seek Track Background
    DrawSolidRoundRect(hdc, rcSeekActual, seekH, Theme::TrackBg, Theme::TrackBg, 0);

    // Chapter / Interval Tick Marks (from reference UI)
    HBRUSH hTickBrush = CreateSolidBrush(Theme::BorderNormal);
    double tickPercents[] = { 0.20, 0.40, 0.60, 0.80 };
    int trackW = seekRight - seekPad;
    for (double pct : tickPercents) {
        int tx = seekPad + static_cast<int>(trackW * pct);
        RECT rcTick = { tx - 1, seekY - 1, tx + 1, seekY + seekH + 1 };
        FillRect(hdc, &rcTick, hTickBrush);
    }
    DeleteObject(hTickBrush);

    // Seek Progress Fill
    double progress = 0.0;
    if (m_currentDuration > 0.0) {
        progress = m_currentPosition / m_currentDuration;
        if (progress < 0.0) progress = 0.0;
        if (progress > 1.0) progress = 1.0;
    }
    int fillW = static_cast<int>(trackW * progress);
    if (fillW > 0) {
        RECT rcFill = { seekPad, seekY, seekPad + fillW, seekY + seekH };
        DrawSolidRoundRect(hdc, rcFill, seekH, Theme::NeonPink, Theme::NeonPink, 0);
    }

    // Scrubber Thumb (glowing white circle with pink border)
    int thumbX = seekPad + fillW;
    int thumbY = seekY + seekH / 2;
    int thumbR = (m_seekHovered || m_userIsSeeking) ? 7 : 5;
    RECT rcThumb = { thumbX - thumbR, thumbY - thumbR, thumbX + thumbR, thumbY + thumbR };
    DrawSolidRoundRect(hdc, rcThumb, thumbR * 2, Theme::ThumbFill, Theme::NeonPink, 2);

    // 4. Controls Row (Below seek bar)
    int btnY = rcPanel.top + 28;
    int btnH = 32;
    int x = rcPanel.left + 16;
    int pad = 6;

    SetBkMode(hdc, TRANSPARENT);

    auto drawPillBtn = [&](ButtonId id, RECT& outRc, int w, const std::wstring& text, bool primary) {
        outRc = { x, btnY, x + w, btnY + btnH };
        bool isHovered = (m_hoveredBtn == id);
        bool isPressed = (m_pressedBtn == id);

        COLORREF fill = isPressed ? Theme::ButtonBgActive : (isHovered ? Theme::ButtonBgHover : Theme::ButtonBg);
        COLORREF border = isHovered ? Theme::NeonPinkHover : Theme::NeonPink;
        COLORREF textCol = isHovered ? Theme::TextPrimary : Theme::NeonPink;

        DrawSolidRoundRect(hdc, outRc, 8, fill, border, 1);

        SelectObject(hdc, primary ? m_hFontBold : m_hFontNormal);
        SetTextColor(hdc, textCol);
        DrawTextW(hdc, text.c_str(), -1, &outRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        x += w + pad;
    };

    // Time Indicator (00:00 / 00:00 or -00:00 / 00:00)
    {
        std::wstring leftTime = m_timeRemainingMode
            ? (L"-" + formatTime(std::max(0.0, m_currentDuration - m_currentPosition)))
            : formatTime(m_currentPosition);
        std::wstring totalTime = formatTime(m_currentDuration);
        std::wstring timeStr = leftTime + L" / " + totalTime;

        m_rcTime = { x, btnY, x + 115, btnY + btnH };
        SelectObject(hdc, m_hFontBold);
        SetTextColor(hdc, Theme::TextPrimary);
        DrawTextW(hdc, timeStr.c_str(), -1, &m_rcTime, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        x += 118;
    }

    // Skip -10s Button (|◀)
    drawPillBtn(ButtonId::SkipBack10, m_rcBtnSkipBack10, 32, L"|◀", false);

    // Play / Pause Button (❚❚ / ▶)
    std::wstring playText = m_isPlaying ? L"❚❚" : L"▶";
    drawPillBtn(ButtonId::PlayPause, m_rcBtnPlayPause, 36, playText, true);

    // Skip +10s Button (▶|)
    drawPillBtn(ButtonId::SkipFwd10, m_rcBtnSkipFwd10, 32, L"▶|", false);

    // Speaker / Mute Button
    std::wstring muteIcon = (m_isMuted || m_volume <= 0.0) ? L"🔇" : L"🔊";
    drawPillBtn(ButtonId::Mute, m_rcBtnMute, 32, muteIcon, false);

    // Volume Slider Track
    int volTrackW = 60;
    int volTrackH = 4;
    int vTrackX = x + 2;
    int vTrackY = btnY + (btnH - volTrackH) / 2;
    m_rcVolTrack = { vTrackX - 4, vTrackY - 6, vTrackX + volTrackW + 4, vTrackY + volTrackH + 6 };
    RECT rcVolTrackActual = { vTrackX, vTrackY, vTrackX + volTrackW, vTrackY + volTrackH };
    DrawSolidRoundRect(hdc, rcVolTrackActual, volTrackH, Theme::TrackBg, Theme::TrackBg, 0);

    double vProgress = m_isMuted ? 0.0 : (m_volume / 100.0);
    if (vProgress < 0.0) vProgress = 0.0;
    if (vProgress > 1.0) vProgress = 1.0;
    int vFillW = static_cast<int>(volTrackW * vProgress);
    if (vFillW > 0) {
        RECT rcVFill = { vTrackX, vTrackY, vTrackX + vFillW, vTrackY + volTrackH };
        DrawSolidRoundRect(hdc, rcVFill, volTrackH, Theme::NeonPink, Theme::NeonPink, 0);
    }
    // Volume thumb
    int vtX = vTrackX + vFillW;
    int vtY = vTrackY + volTrackH / 2;
    int vtR = 4;
    RECT rcVThumb = { vtX - vtR, vtY - vtR, vtX + vtR, vtY + vtR };
    DrawSolidRoundRect(hdc, rcVThumb, vtR * 2, Theme::ThumbFill, Theme::NeonPink, 1);

    // Right-aligned Controls (Adaptive layout for narrower viewports / open sidebar)
    int leftEnd = vTrackX + volTrackW + 14;
    int rx = rcPanel.right - 14;
    int availRight = rx - leftEnd;

    int pillW = (availRight < 620) ? 42 : 50;
    int rPad = (availRight < 620) ? 4 : pad;
    bool showAll = (availRight >= 510);
    bool showMid = (availRight >= 360);

    // Clear rects for any hidden adaptive buttons
    m_rcBtnAutoRefresh = { 0, 0, 0, 0 };
    m_rcBtnShuffle = { 0, 0, 0, 0 };
    m_rcBtnEqualizer = { 0, 0, 0, 0 };
    m_rcBtnScreenshot = { 0, 0, 0, 0 };

    auto drawPillBtnRight = [&](ButtonId id, RECT& outRc, int w, const std::wstring& text, bool isActive = false) {
        rx -= w;
        outRc = { rx, btnY, rx + w, btnY + btnH };
        bool isHovered = (m_hoveredBtn == id);
        bool isPressed = (m_pressedBtn == id);

        COLORREF fill = isPressed ? Theme::ButtonBgActive
                      : (isActive ? (Theme::isLightTheme() ? RGB(255, 220, 236) : RGB(58, 10, 32))
                      : (isHovered ? Theme::ButtonBgHover : Theme::ButtonBg));
        COLORREF border = (isHovered || isActive) ? Theme::NeonPinkHover : Theme::NeonPink;
        COLORREF textCol = (isHovered || isActive) ? Theme::TextPrimary : Theme::NeonPink;

        DrawSolidRoundRect(hdc, outRc, 8, fill, border, isActive ? 2 : 1);

        SelectObject(hdc, isActive ? m_hFontBold : m_hFontNormal);
        SetTextColor(hdc, textCol);
        DrawTextW(hdc, text.c_str(), -1, &outRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        rx -= rPad;
    };

    std::wstring loopLabel = (m_loopMode == 1) ? L"LOOP 1"
                           : (m_loopMode == 2 ? L"LOOP A"
                           : (m_loopMode == 3 ? L"A-B" : L"LOOP"));

    drawPillBtnRight(ButtonId::Fullscreen, m_rcBtnFullscreen, 32, m_isFullScreen ? L"⤢" : L"⛶");
    drawPillBtnRight(ButtonId::OpenUrl, m_rcBtnOpenUrl, pillW, L"URL");
    drawPillBtnRight(ButtonId::OpenFile, m_rcBtnOpenFile, pillW, L"FILE");
    if (showMid) {
        drawPillBtnRight(ButtonId::Screenshot, m_rcBtnScreenshot, pillW, L"SNAP");
        drawPillBtnRight(ButtonId::Equalizer, m_rcBtnEqualizer, pillW, L"EQ");
    }
    drawPillBtnRight(ButtonId::Quality, m_rcBtnQuality, pillW, m_qualityText.empty() ? L"4K" : m_qualityText);
    drawPillBtnRight(ButtonId::Speed, m_rcBtnSpeed, pillW, m_speedText);
    drawPillBtnRight(ButtonId::Subtitles, m_rcBtnSubtitles, pillW, L"CC");
    if (showAll) {
        drawPillBtnRight(ButtonId::AutoRefresh, m_rcBtnAutoRefresh, pillW, L"AUTO", m_isAutoRefresh);
        drawPillBtnRight(ButtonId::Shuffle, m_rcBtnShuffle, pillW, L"SHUF", m_isShuffled);
    }
    drawPillBtnRight(ButtonId::Loop, m_rcBtnLoop, pillW, loopLabel, m_loopMode != 0);
}

void ControlBar::handleMouseMove(int x, int y) {
    if (!m_trackingMouse) {
        TRACKMOUSEEVENT tme = { sizeof(TRACKMOUSEEVENT), TME_LEAVE, m_hWnd, 0 };
        TrackMouseEvent(&tme);
        m_trackingMouse = true;
    }

    ButtonId newHover = ButtonId::None;
    if (PtInRect(m_rcBtnSkipBack10, x, y)) newHover = ButtonId::SkipBack10;
    else if (PtInRect(m_rcBtnPlayPause, x, y)) newHover = ButtonId::PlayPause;
    else if (PtInRect(m_rcBtnSkipFwd10, x, y)) newHover = ButtonId::SkipFwd10;
    else if (PtInRect(m_rcBtnMute, x, y)) newHover = ButtonId::Mute;
    else if (PtInRect(m_rcBtnLoop, x, y)) newHover = ButtonId::Loop;
    else if (PtInRect(m_rcBtnShuffle, x, y)) newHover = ButtonId::Shuffle;
    else if (PtInRect(m_rcBtnAutoRefresh, x, y)) newHover = ButtonId::AutoRefresh;
    else if (PtInRect(m_rcBtnSubtitles, x, y)) newHover = ButtonId::Subtitles;
    else if (PtInRect(m_rcBtnSpeed, x, y)) newHover = ButtonId::Speed;
    else if (PtInRect(m_rcBtnQuality, x, y)) newHover = ButtonId::Quality;
    else if (PtInRect(m_rcBtnEqualizer, x, y)) newHover = ButtonId::Equalizer;
    else if (PtInRect(m_rcBtnScreenshot, x, y)) newHover = ButtonId::Screenshot;
    else if (PtInRect(m_rcBtnOpenFile, x, y)) newHover = ButtonId::OpenFile;
    else if (PtInRect(m_rcBtnOpenUrl, x, y)) newHover = ButtonId::OpenUrl;
    else if (PtInRect(m_rcBtnFullscreen, x, y)) newHover = ButtonId::Fullscreen;

    bool newSeekHover = (y >= m_rcSeekTrack.top && y <= m_rcSeekTrack.bottom &&
                         x >= m_rcSeekTrack.left && x <= m_rcSeekTrack.right);
    bool newVolHover = PtInRect(m_rcVolTrack, x, y);

    if (m_userIsSeeking && m_rcSeekTrack.right > m_rcSeekTrack.left) {
        int trackW = m_rcSeekTrack.right - m_rcSeekTrack.left;
        double ratio = static_cast<double>(x - m_rcSeekTrack.left) / trackW;
        if (ratio < 0.0) ratio = 0.0;
        if (ratio > 1.0) ratio = 1.0;
        m_currentPosition = ratio * m_currentDuration;
        if (m_onSeek) m_onSeek(m_currentPosition);
    }

    if (m_userIsVoluming && m_rcVolTrack.right > m_rcVolTrack.left) {
        int trackW = m_rcVolTrack.right - m_rcVolTrack.left;
        double ratio = static_cast<double>(x - m_rcVolTrack.left) / trackW;
        if (ratio < 0.0) ratio = 0.0;
        if (ratio > 1.0) ratio = 1.0;
        m_volume = ratio * 100.0;
        if (m_onVolume) m_onVolume(m_volume);
    }

    if (newHover != m_hoveredBtn || newSeekHover != m_seekHovered || newVolHover != m_volHovered || m_userIsSeeking || m_userIsVoluming) {
        m_hoveredBtn = newHover;
        m_seekHovered = newSeekHover;
        m_volHovered = newVolHover;
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}

void ControlBar::handleMouseDown(int x, int y) {
    SetCapture(m_hWnd);

    if (m_hoveredBtn != ButtonId::None) {
        m_pressedBtn = m_hoveredBtn;
        InvalidateRect(m_hWnd, nullptr, FALSE);
        return;
    }

    if (PtInRect(m_rcTime, x, y)) {
        if (m_onTimeFormatToggled) {
            m_onTimeFormatToggled();
        } else {
            m_timeRemainingMode = !m_timeRemainingMode;
            InvalidateRect(m_hWnd, nullptr, FALSE);
        }
        return;
    }

    if (y >= m_rcSeekTrack.top && y <= m_rcSeekTrack.bottom &&
        x >= m_rcSeekTrack.left && x <= m_rcSeekTrack.right) {
        m_userIsSeeking = true;
        int trackW = m_rcSeekTrack.right - m_rcSeekTrack.left;
        double ratio = static_cast<double>(x - m_rcSeekTrack.left) / trackW;
        if (ratio < 0.0) ratio = 0.0;
        if (ratio > 1.0) ratio = 1.0;
        m_currentPosition = ratio * m_currentDuration;
        if (m_onSeek) m_onSeek(m_currentPosition);
        InvalidateRect(m_hWnd, nullptr, FALSE);
        return;
    }

    if (PtInRect(m_rcVolTrack, x, y)) {
        m_userIsVoluming = true;
        int trackW = m_rcVolTrack.right - m_rcVolTrack.left;
        double ratio = static_cast<double>(x - m_rcVolTrack.left) / trackW;
        if (ratio < 0.0) ratio = 0.0;
        if (ratio > 1.0) ratio = 1.0;
        m_volume = ratio * 100.0;
        if (m_onVolume) m_onVolume(m_volume);
        InvalidateRect(m_hWnd, nullptr, FALSE);
        return;
    }
}

void ControlBar::handleMouseUp(int x, int y) {
    ReleaseCapture();

    if (m_userIsSeeking) {
        m_userIsSeeking = false;
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }

    if (m_userIsVoluming) {
        m_userIsVoluming = false;
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }

    if (m_pressedBtn != ButtonId::None) {
        ButtonId clicked = m_pressedBtn;
        m_pressedBtn = ButtonId::None;
        InvalidateRect(m_hWnd, nullptr, FALSE);

        if (clicked == m_hoveredBtn) {
            switch (clicked) {
                case ButtonId::SkipBack10:
                    if (m_onSeekRelative) m_onSeekRelative(-10.0);
                    break;
                case ButtonId::PlayPause:
                    if (m_onPlayPause) m_onPlayPause();
                    break;
                case ButtonId::SkipFwd10:
                    if (m_onSeekRelative) m_onSeekRelative(10.0);
                    break;
                case ButtonId::Mute:
                    if (m_onMute) m_onMute();
                    break;
                case ButtonId::Loop:
                    if (m_onLoopClicked) m_onLoopClicked();
                    break;
                case ButtonId::Shuffle:
                    if (m_onShuffleClicked) m_onShuffleClicked();
                    break;
                case ButtonId::AutoRefresh:
                    if (m_onAutoRefreshClicked) m_onAutoRefreshClicked();
                    break;
                case ButtonId::Subtitles:
                    if (m_onSubtitles) m_onSubtitles();
                    break;
                case ButtonId::Speed:
                    if (m_onSpeed) m_onSpeed();
                    break;
                case ButtonId::OpenFile:
                    if (m_onOpenFile) m_onOpenFile();
                    break;
                case ButtonId::OpenUrl:
                    if (m_onOpenUrl) m_onOpenUrl();
                    break;
                case ButtonId::Screenshot:
                    if (m_onScreenshot) m_onScreenshot();
                    break;
                case ButtonId::Equalizer:
                    if (m_onEqualizer) m_onEqualizer();
                    break;
                case ButtonId::Quality:
                    if (m_onQualityClicked) m_onQualityClicked();
                    break;
                case ButtonId::Fullscreen:
                    if (m_onFullscreen) m_onFullscreen();
                    break;
                default:
                    break;
            }
        }
    }
}

LRESULT CALLBACK ControlBar::WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    ControlBar* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<ControlBar*>(cs->lpCreateParams);
        SetWindowLongPtrW(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<ControlBar*>(GetWindowLongPtrW(hWnd, GWLP_USERDATA));
    }

    if (!self) {
        return DefWindowProcW(hWnd, msg, wParam, lParam);
    }

    switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);

            RECT rc;
            GetClientRect(hWnd, &rc);
            int w = rc.right - rc.left;
            int h = rc.bottom - rc.top;

            // Double buffered rendering for 60fps flicker-free paint
            HDC memDC = CreateCompatibleDC(hdc);
            HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
            HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);

            self->paint(memDC, w, h);

            BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);

            SelectObject(memDC, oldBmp);
            DeleteObject(memBmp);
            DeleteDC(memDC);

            EndPaint(hWnd, &ps);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1; // Prevent flicker

        case WM_MOUSEMOVE: {
            int x = static_cast<short>(LOWORD(lParam));
            int y = static_cast<short>(HIWORD(lParam));
            self->handleMouseMove(x, y);
            return 0;
        }

        case WM_LBUTTONDOWN: {
            int x = static_cast<short>(LOWORD(lParam));
            int y = static_cast<short>(HIWORD(lParam));
            self->handleMouseDown(x, y);
            return 0;
        }

        case WM_LBUTTONUP: {
            int x = static_cast<short>(LOWORD(lParam));
            int y = static_cast<short>(HIWORD(lParam));
            self->handleMouseUp(x, y);
            return 0;
        }

        case WM_MOUSELEAVE: {
            self->m_trackingMouse = false;
            self->m_hoveredBtn = ButtonId::None;
            self->m_seekHovered = false;
            self->m_volHovered = false;
            InvalidateRect(hWnd, nullptr, FALSE);
            return 0;
        }
    }

    return DefWindowProcW(hWnd, msg, wParam, lParam);
}
