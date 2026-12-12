#include "ui/OsdOverlay.hpp"
#include "ui/Theme.hpp"

namespace {
constexpr const wchar_t* OSD_CLASS = L"Hyler_OsdOverlay";
constexpr UINT_PTR TIMER_CENTER_HIDE = 9001;
constexpr UINT_PTR TIMER_PROMPT_HIDE = 9002;
constexpr UINT_PTR TIMER_HEADER_HIDE = 9003;
constexpr UINT_PTR TIMER_TOAST_HIDE  = 9004;
constexpr UINT CENTER_DURATION_MS = 850;
constexpr UINT PROMPT_DURATION_MS = 3200;
constexpr UINT HEADER_DURATION_MS = 3500;
constexpr UINT TOAST_DURATION_MS  = 2200;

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
} // namespace

OsdOverlay::OsdOverlay() = default;

OsdOverlay::~OsdOverlay() {
    if (m_hFontHeaderTitle) DeleteObject(m_hFontHeaderTitle);
    if (m_hFontHeaderSub) DeleteObject(m_hFontHeaderSub);
    if (m_hFontTitle) DeleteObject(m_hFontTitle);
    if (m_hFontBody) DeleteObject(m_hFontBody);
    if (m_hFontSmall) DeleteObject(m_hFontSmall);
    if (m_hWnd) {
        DestroyWindow(m_hWnd);
        m_hWnd = nullptr;
    }
}

bool OsdOverlay::create(HWND parentHwnd) {
    m_parentHwnd = parentHwnd;

    static bool classRegistered = false;
    if (!classRegistered) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(WNDCLASSEXW);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = OsdOverlay::WndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
        wc.lpszClassName = OSD_CLASS;
        if (!RegisterClassExW(&wc)) {
            return false;
        }
        classRegistered = true;
    }

    m_hWnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE,
        OSD_CLASS,
        L"",
        WS_POPUP | WS_VISIBLE,
        0, 0, 100, 100,
        parentHwnd,
        nullptr,
        GetModuleHandleW(nullptr),
        this
    );

    if (!m_hWnd) return false;

    // Use black RGB(0,0,0) as transparent colorkey
    SetLayeredWindowAttributes(m_hWnd, RGB(0, 0, 0), 0, LWA_COLORKEY);

    m_hFontHeaderTitle = CreateFontW(
        -20, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
    );

    m_hFontHeaderSub = CreateFontW(
        -12, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
    );

    m_hFontTitle = CreateFontW(
        -14, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
    );

    m_hFontBody = CreateFontW(
        -12, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
    );

    m_hFontSmall = CreateFontW(
        -11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
    );

    return true;
}

void OsdOverlay::updateBounds(int x, int y, int width, int height) {
    if (m_hWnd) {
        SetWindowPos(m_hWnd, HWND_TOP, x, y, width, height, SWP_NOACTIVATE | SWP_NOOWNERZORDER);
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}

void OsdOverlay::setPlaybackState(bool isPlaying) {
    m_isPaused = !isPlaying;
    if (m_isPaused) {
        m_centerIcon = CenterIcon::Pause;
        m_showHeader = true;
        if (m_hWnd) {
            KillTimer(m_hWnd, TIMER_CENTER_HIDE);
            KillTimer(m_hWnd, TIMER_HEADER_HIDE);
            InvalidateRect(m_hWnd, nullptr, FALSE);
        }
    } else {
        m_centerIcon = CenterIcon::Play;
        if (m_hWnd) {
            SetTimer(m_hWnd, TIMER_CENTER_HIDE, CENTER_DURATION_MS, nullptr);
            SetTimer(m_hWnd, TIMER_HEADER_HIDE, 800, nullptr);
            InvalidateRect(m_hWnd, nullptr, FALSE);
        }
    }
}

void OsdOverlay::setResolutionInfo(const std::wstring& resInfo) {
    m_resolutionInfo = resInfo;
    if (m_hWnd && m_isPaused) {
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}

void OsdOverlay::showPlayIcon() {
    m_centerIcon = CenterIcon::Play;
    if (m_hWnd) {
        SetTimer(m_hWnd, TIMER_CENTER_HIDE, CENTER_DURATION_MS, nullptr);
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}

void OsdOverlay::showPauseIcon() {
    m_centerIcon = CenterIcon::Pause;
    if (m_hWnd) {
        SetTimer(m_hWnd, TIMER_CENTER_HIDE, CENTER_DURATION_MS, nullptr);
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}

void OsdOverlay::showSeekIcon(bool forward) {
    m_centerIcon = forward ? CenterIcon::SeekForward : CenterIcon::SeekBack;
    if (m_hWnd) {
        SetTimer(m_hWnd, TIMER_CENTER_HIDE, CENTER_DURATION_MS, nullptr);
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}

void OsdOverlay::showScreenshotPrompt(const std::wstring& filename, const std::wstring& folderPath) {
    m_showScreenshotPrompt = true;
    m_screenshotFile = filename;
    m_screenshotFolder = folderPath;
    if (m_hWnd) {
        SetTimer(m_hWnd, TIMER_PROMPT_HIDE, PROMPT_DURATION_MS, nullptr);
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}

void OsdOverlay::setMediaTitle(const std::wstring& title, const std::wstring& subtitle) {
    m_mediaTitle = title;
    m_mediaSubtitle = subtitle;
    if (m_hWnd) {
        m_showHeader = true;
        SetTimer(m_hWnd, TIMER_HEADER_HIDE, HEADER_DURATION_MS, nullptr);
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}

void OsdOverlay::showHeader(bool show) {
    m_showHeader = show;
    if (m_hWnd) {
        if (show) SetTimer(m_hWnd, TIMER_HEADER_HIDE, HEADER_DURATION_MS, nullptr);
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}

void OsdOverlay::hide() {
    m_centerIcon = CenterIcon::None;
    m_showScreenshotPrompt = false;
    m_showHeader = false;
    if (m_hWnd) InvalidateRect(m_hWnd, nullptr, FALSE);
}

void OsdOverlay::paint(HDC hdc, int width, int height) {
    // 1. Transparent Colorkey Background (Pure Black)
    RECT rcFull = {0, 0, width, height};
    HBRUSH hBlack = CreateSolidBrush(RGB(0, 0, 0));
    FillRect(hdc, &rcFull, hBlack);
    DeleteObject(hBlack);

    SetBkMode(hdc, TRANSPARENT);

    // 2. Center HUD: Circular Play/Pause button flanked by 10s skips (from reference UI)
    if (m_centerIcon != CenterIcon::None) {
        int cx = width / 2;
        int cy = height / 2;
        int centerD = 84;
        int skipD = 48;
        int skipOffset = 80;

        // Left Skip -10s Badge
        int leftX = cx - skipOffset;
        RECT rcLeft = { leftX - skipD / 2, cy - skipD / 2, leftX + skipD / 2, cy + skipD / 2 };
        bool leftActive = (m_centerIcon == CenterIcon::SeekBack);
        DrawSolidRoundRect(hdc, rcLeft, skipD, Theme::PanelBg, leftActive ? Theme::NeonPink : Theme::BorderNormal, leftActive ? 2 : 1);
        SelectObject(hdc, m_hFontSmall);
        SetTextColor(hdc, leftActive ? Theme::NeonPink : Theme::TextSecondary);
        DrawTextW(hdc, L"↺ 10s", -1, &rcLeft, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        // Right Skip +10s Badge
        int rightX = cx + skipOffset;
        RECT rcRight = { rightX - skipD / 2, cy - skipD / 2, rightX + skipD / 2, cy + skipD / 2 };
        bool rightActive = (m_centerIcon == CenterIcon::SeekForward);
        DrawSolidRoundRect(hdc, rcRight, skipD, Theme::PanelBg, rightActive ? Theme::NeonPink : Theme::BorderNormal, rightActive ? 2 : 1);
        SelectObject(hdc, m_hFontSmall);
        SetTextColor(hdc, rightActive ? Theme::NeonPink : Theme::TextSecondary);
        DrawTextW(hdc, L"10s ↻", -1, &rcRight, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        // Center Circular Play / Pause Button
        RECT rcCenter = { cx - centerD / 2, cy - centerD / 2, cx + centerD / 2, cy + centerD / 2 };
        DrawSolidRoundRect(hdc, rcCenter, centerD, Theme::PanelBg, Theme::NeonPink, 2);

        if (m_centerIcon == CenterIcon::Play || m_centerIcon == CenterIcon::SeekForward) {
            // Draw Play Triangle
            POINT pts[3];
            int triW = 24;
            int triH = 30;
            pts[0] = { cx - triW / 3, cy - triH / 2 };
            pts[1] = { cx - triW / 3, cy + triH / 2 };
            pts[2] = { cx + (2 * triW) / 3, cy };

            HBRUSH hPinkBr = CreateSolidBrush(Theme::NeonPink);
            HPEN hPinkPen = CreatePen(PS_SOLID, 1, Theme::NeonPink);
            HPEN oP = (HPEN)SelectObject(hdc, hPinkPen);
            HBRUSH oB = (HBRUSH)SelectObject(hdc, hPinkBr);

            Polygon(hdc, pts, 3);

            SelectObject(hdc, oP);
            SelectObject(hdc, oB);
            DeleteObject(hPinkPen);
            DeleteObject(hPinkBr);
        } else if (m_centerIcon == CenterIcon::Pause || m_centerIcon == CenterIcon::SeekBack) {
            // Draw Two Pause Bars
            int barW = 8;
            int barH = 28;
            int gap = 8;

            HBRUSH hPinkBr = CreateSolidBrush(Theme::NeonPink);
            HBRUSH oB = (HBRUSH)SelectObject(hdc, hPinkBr);
            HPEN hNull = (HPEN)GetStockObject(NULL_PEN);
            HPEN oP = (HPEN)SelectObject(hdc, hNull);

            // Left bar
            Rectangle(hdc, cx - barW - gap / 2, cy - barH / 2, cx - gap / 2, cy + barH / 2);
            // Right bar
            Rectangle(hdc, cx + gap / 2, cy - barH / 2, cx + barW + gap / 2, cy + barH / 2);

            SelectObject(hdc, oP);
            SelectObject(hdc, oB);
            DeleteObject(hPinkBr);

            // Resolution Badge right below Pause button when paused
            if (m_isPaused && !m_resolutionInfo.empty()) {
                int badgeW = 220;
                int badgeH = 26;
                int badgeY = cy + centerD / 2 + 12;
                RECT rcResBadge = { cx - badgeW / 2, badgeY, cx + badgeW / 2, badgeY + badgeH };
                DrawSolidRoundRect(hdc, rcResBadge, 10, Theme::PanelBg, Theme::NeonPink, 1);
                SelectObject(hdc, m_hFontBody);
                SetTextColor(hdc, Theme::NeonPink);
                DrawTextW(hdc, m_resolutionInfo.c_str(), -1, &rcResBadge, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
        }
    }

    // 3. Top Header: Title and Subtitle (like reference UI)
    if (m_showHeader && !m_mediaTitle.empty()) {
        int padX = 28;
        int padY = 22;

        RECT rcTitle = { padX, padY, width - padX, padY + 30 };
        SelectObject(hdc, m_hFontHeaderTitle);
        SetTextColor(hdc, Theme::TextPrimary);
        DrawTextW(hdc, m_mediaTitle.c_str(), -1, &rcTitle, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);

        if (!m_mediaSubtitle.empty()) {
            RECT rcSub = { padX, padY + 32, width - padX, padY + 54 };
            SelectObject(hdc, m_hFontHeaderSub);
            SetTextColor(hdc, m_isPaused ? Theme::NeonPink : Theme::TextSecondary);
            DrawTextW(hdc, m_mediaSubtitle.c_str(), -1, &rcSub, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
    }

    // 4. Top Screenshot Prompt Toast Banner
    if (m_showScreenshotPrompt) {
        int cardW = 440;
        int cardH = 72;
        int cardX = (width - cardW) / 2;
        int cardY = 24;
        RECT rcCard = { cardX, cardY, cardX + cardW, cardY + cardH };

        // Card Container with neon pink border
        DrawSolidRoundRect(hdc, rcCard, 12, Theme::PanelBg, Theme::NeonPink, 2);

        // Header Title: 📷 SCREENSHOT CAPTURED
        RECT rcHeader = { cardX + 16, cardY + 8, cardX + cardW - 16, cardY + 28 };
        SelectObject(hdc, m_hFontTitle);
        SetTextColor(hdc, Theme::NeonPink);
        DrawTextW(hdc, L"📷 SCREENSHOT CAPTURED", -1, &rcHeader, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        // Filename
        RECT rcFile = { cardX + 16, cardY + 28, cardX + cardW - 16, cardY + 48 };
        SelectObject(hdc, m_hFontBody);
        SetTextColor(hdc, Theme::TextPrimary);
        DrawTextW(hdc, m_screenshotFile.c_str(), -1, &rcFile, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        // Folder Path
        RECT rcFolder = { cardX + 16, cardY + 48, cardX + cardW - 16, cardY + 66 };
        SelectObject(hdc, m_hFontSmall);
        SetTextColor(hdc, Theme::TextSecondary);
        std::wstring locStr = L"Saved to: " + m_screenshotFolder;
        DrawTextW(hdc, locStr.c_str(), -1, &rcFolder, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    // 5. Custom Toast Notification (e.g. Green Restore, Red Delete, Sub Delay, A-B Loop)
    if (m_showToast) {
        int cardW = 360;
        int cardH = 56;
        int cardX = (width - cardW) / 2;
        int cardY = m_showScreenshotPrompt ? 106 : 24;
        RECT rcToast = { cardX, cardY, cardX + cardW, cardY + cardH };
        COLORREF acc = (m_toastAccent != 0) ? m_toastAccent : Theme::NeonPink;
        DrawSolidRoundRect(hdc, rcToast, 10, Theme::PanelBg, acc, 2);

        RECT rcT1 = { cardX + 14, cardY + 8, cardX + cardW - 14, cardY + 28 };
        SelectObject(hdc, m_hFontTitle);
        SetTextColor(hdc, acc);
        DrawTextW(hdc, m_toastTitle.c_str(), -1, &rcT1, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        if (!m_toastSub.empty()) {
            RECT rcT2 = { cardX + 14, cardY + 28, cardX + cardW - 14, cardY + 48 };
            SelectObject(hdc, m_hFontSmall);
            SetTextColor(hdc, Theme::TextPrimary);
            DrawTextW(hdc, m_toastSub.c_str(), -1, &rcT2, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
    }

    // 6. Stats Overlay (Top-Right)
    if (m_showStats && !m_statsText.empty()) {
        int sw = 340;
        int sh = 110;
        int sx = std::max(16, width - sw - 20);
        int sy = 20;
        RECT rcStats = { sx, sy, sx + sw, sy + sh };
        DrawSolidRoundRect(hdc, rcStats, 10, Theme::PanelBg, Theme::NeonPink, 1);

        RECT rcStatsText = { sx + 12, sy + 10, sx + sw - 12, sy + sh - 10 };
        SelectObject(hdc, m_hFontSmall);
        SetTextColor(hdc, Theme::TextPrimary);
        DrawTextW(hdc, m_statsText.c_str(), -1, &rcStatsText, DT_LEFT | DT_TOP | DT_WORDBREAK);
    }

    // 7. Recording Indicator Badge (Top-Left)
    if (m_isRecording) {
        RECT rcRec = { 24, 20, 108, 46 };
        DrawSolidRoundRect(hdc, rcRec, 8, RGB(50, 10, 14), Theme::StatusDanger, 2);
        SelectObject(hdc, m_hFontSmall);
        SetTextColor(hdc, Theme::StatusDanger);
        DrawTextW(hdc, L"● REC", -1, &rcRec, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

LRESULT CALLBACK OsdOverlay::WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    OsdOverlay* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<OsdOverlay*>(cs->lpCreateParams);
        SetWindowLongPtrW(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<OsdOverlay*>(GetWindowLongPtrW(hWnd, GWLP_USERDATA));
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

            // Double buffering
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
            return 1;

        case WM_TIMER: {
            if (wParam == TIMER_CENTER_HIDE) {
                KillTimer(hWnd, TIMER_CENTER_HIDE);
                if (!self->m_isPaused) {
                    self->m_centerIcon = CenterIcon::None;
                    InvalidateRect(hWnd, nullptr, FALSE);
                }
                return 0;
            } else if (wParam == TIMER_PROMPT_HIDE) {
                KillTimer(hWnd, TIMER_PROMPT_HIDE);
                self->m_showScreenshotPrompt = false;
                InvalidateRect(hWnd, nullptr, FALSE);
                return 0;
            } else if (wParam == TIMER_HEADER_HIDE) {
                KillTimer(hWnd, TIMER_HEADER_HIDE);
                if (!self->m_isPaused) {
                    self->m_showHeader = false;
                    InvalidateRect(hWnd, nullptr, FALSE);
                }
                return 0;
            } else if (wParam == TIMER_TOAST_HIDE) {
                KillTimer(hWnd, TIMER_TOAST_HIDE);
                self->m_showToast = false;
                InvalidateRect(hWnd, nullptr, FALSE);
                return 0;
            }
            break;
        }
    }

    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

void OsdOverlay::showToast(const std::wstring& title, const std::wstring& subtitle, COLORREF accentColor) {
    m_toastTitle = title;
    m_toastSub = subtitle;
    m_toastAccent = accentColor;
    m_showToast = true;
    if (m_hWnd) {
        ShowWindow(m_hWnd, SW_SHOWNA);
        SetTimer(m_hWnd, TIMER_TOAST_HIDE, TOAST_DURATION_MS, nullptr);
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}

void OsdOverlay::setStatsOverlay(bool visible, const std::wstring& statsText) {
    m_showStats = visible;
    m_statsText = statsText;
    if (m_hWnd) {
        if (visible) ShowWindow(m_hWnd, SW_SHOWNA);
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}

void OsdOverlay::setRecordingIndicator(bool recording) {
    m_isRecording = recording;
    if (m_hWnd) {
        if (recording) ShowWindow(m_hWnd, SW_SHOWNA);
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}
