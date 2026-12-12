#include "ui/VideoWidget.hpp"
#include "ui/Theme.hpp"
#include <algorithm>
#include <cmath>
#include <random>

namespace {
constexpr const wchar_t* VIDEO_WIDGET_CLASS = L"Hyler_VideoWidget";
constexpr UINT_PTR BACKDROP_ANIM_TIMER = 6201;

// 4x4 Bayer ordered dithering matrix normalized [0..15]
constexpr int kBayer4x4[4][4] = {
    {  0,  8,  2, 10 },
    { 12,  4, 14,  6 },
    {  3, 11,  1,  9 },
    { 15,  7, 13,  5 }
};
} // namespace

VideoWidget::VideoWidget() = default;

VideoWidget::~VideoWidget() {
    if (m_hWnd) {
        KillTimer(m_hWnd, BACKDROP_ANIM_TIMER);
        DestroyWindow(m_hWnd);
        m_hWnd = nullptr;
    }
}

bool VideoWidget::create(HWND parentHwnd, int x, int y, int width, int height) {
    static bool classRegistered = false;
    if (!classRegistered) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(WNDCLASSEXW);
        wc.style = CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = VideoWidget::WndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
        wc.lpszClassName = VIDEO_WIDGET_CLASS;
        if (!RegisterClassExW(&wc)) {
            return false;
        }
        classRegistered = true;
    }

    // Initialize particles
    m_particles.resize(45);
    std::mt19937 rng(42);
    std::uniform_real_distribution<float> dist01(0.0f, 1.0f);
    for (auto& p : m_particles) {
        p.x = dist01(rng);
        p.y = dist01(rng);
        p.vx = (dist01(rng) - 0.5f) * 0.0025f;
        p.vy = (dist01(rng) - 0.5f) * 0.0025f;
        p.r = 1.5f + dist01(rng) * 2.5f;
    }

    m_hWnd = CreateWindowExW(
        0,
        VIDEO_WIDGET_CLASS,
        L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        x, y, width, height,
        parentHwnd,
        nullptr,
        GetModuleHandleW(nullptr),
        this
    );

    if (m_hWnd) {
        updateAnimationTimer();
    }
    return m_hWnd != nullptr;
}

void VideoWidget::setBounds(int x, int y, int width, int height) {
    if (m_hWnd) {
        SetWindowPos(m_hWnd, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

void VideoWidget::setHasMedia(bool hasMedia) {
    if (m_hasMedia == hasMedia) return;
    m_hasMedia = hasMedia;
    updateAnimationTimer();
    if (!m_hasMedia && m_hWnd) {
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}

void VideoWidget::setBackdropStyle(int style) {
    if (style < 0 || style > 4) style = 0;
    m_backdropStyle = static_cast<BackdropStyle>(style);
    updateAnimationTimer();
    if (m_hWnd && !m_hasMedia) {
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}

void VideoWidget::refreshTheme() {
    updateAnimationTimer();
    if (m_hWnd && !m_hasMedia) {
        InvalidateRect(m_hWnd, nullptr, FALSE);
    }
}

void VideoWidget::updateAnimationTimer() {
    if (!m_hWnd) return;
    KillTimer(m_hWnd, BACKDROP_ANIM_TIMER);
    if (m_hasMedia || m_backdropStyle == BackdropStyle::MinimalistOled ||
        Theme::g_motion == Theme::MotionProfile::Reduced) {
        return;
    }
    UINT interval = (Theme::g_motion == Theme::MotionProfile::Showcase) ? 16 : 33;
    SetTimer(m_hWnd, BACKDROP_ANIM_TIMER, interval, nullptr);
}

void VideoWidget::paintBackdrop(HDC hdc, int w, int h) {
    if (w <= 0 || h <= 0) return;

    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
    HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);

    COLORREF bgCol = Theme::BgDark;
    COLORREF accCol = Theme::NeonPink;
    BYTE accR = GetRValue(accCol), accG = GetGValue(accCol), accB = GetBValue(accCol);
    BYTE bgR = GetRValue(bgCol), bgG = GetGValue(bgCol), bgB = GetBValue(bgCol);

    RECT rc = { 0, 0, w, h };
    HBRUSH hBg = CreateSolidBrush(bgCol);
    FillRect(memDC, &rc, hBg);
    DeleteObject(hBg);

    if (m_backdropStyle == BackdropStyle::DitherWaves) {
        // Render low-res Bayer-dithered wave buffer (1/4 scale) and stretch cleanly
        int dw = std::max(64, w / 4);
        int dh = std::max(48, h / 4);
        m_dibPixels.resize(static_cast<size_t>(dw) * dh);
        float t = static_cast<float>(m_animTime);
        DWORD bgPx = (static_cast<DWORD>(bgR) << 16) | (static_cast<DWORD>(bgG) << 8) | bgB;
        DWORD acPx = (static_cast<DWORD>(accR / 3) << 16) | (static_cast<DWORD>(accG / 3) << 8) | (accB / 3);
        DWORD acBright = (static_cast<DWORD>(accR / 2) << 16) | (static_cast<DWORD>(accG / 2) << 8) | (accB / 2);

        for (int y = 0; y < dh; ++y) {
            float ny = static_cast<float>(y) / dh;
            for (int x = 0; x < dw; ++x) {
                float nx = static_cast<float>(x) / dw;
                float wave = std::sin(nx * 6.5f + t * 1.3f) * 0.35f +
                             std::cos(ny * 5.0f - t * 0.9f) * 0.30f +
                             std::sin((nx + ny) * 4.0f + t * 0.7f) * 0.25f;
                float val = (wave + 0.9f) * 0.5f; // ~0..1
                float threshold = (kBayer4x4[y & 3][x & 3] + 0.5f) / 16.0f;
                if (val > threshold + 0.22f) {
                    m_dibPixels[static_cast<size_t>(y) * dw + x] = acBright;
                } else if (val > threshold) {
                    m_dibPixels[static_cast<size_t>(y) * dw + x] = acPx;
                } else {
                    m_dibPixels[static_cast<size_t>(y) * dw + x] = bgPx;
                }
            }
        }
        BITMAPINFO bmi = {};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = dw;
        bmi.bmiHeader.biHeight = -dh;
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;
        StretchDIBits(memDC, 0, 0, w, h, 0, 0, dw, dh, m_dibPixels.data(), &bmi, DIB_RGB_COLORS, SRCCOPY);
    } else if (m_backdropStyle == BackdropStyle::Particles) {
        HPEN hLinePen = CreatePen(PS_SOLID, 1, RGB(accR / 3, accG / 3, accB / 3));
        HBRUSH hDotBr = CreateSolidBrush(accCol);
        HPEN oP = (HPEN)SelectObject(memDC, hLinePen);
        HBRUSH oB = (HBRUSH)SelectObject(memDC, hDotBr);

        float mx = static_cast<float>(m_mousePos.x) / std::max(1, w);
        float my = static_cast<float>(m_mousePos.y) / std::max(1, h);

        for (size_t i = 0; i < m_particles.size(); ++i) {
            int x1 = static_cast<int>(m_particles[i].x * w);
            int y1 = static_cast<int>(m_particles[i].y * h);

            // Subtle mouse connection
            float mdx = m_particles[i].x - mx;
            float mdy = m_particles[i].y - my;
            if (mdx * mdx + mdy * mdy < 0.03f) {
                MoveToEx(memDC, x1, y1, nullptr);
                LineTo(memDC, m_mousePos.x, m_mousePos.y);
            }

            for (size_t j = i + 1; j < m_particles.size(); ++j) {
                float dx = m_particles[i].x - m_particles[j].x;
                float dy = m_particles[i].y - m_particles[j].y;
                if (dx * dx + dy * dy < 0.022f) {
                    int x2 = static_cast<int>(m_particles[j].x * w);
                    int y2 = static_cast<int>(m_particles[j].y * h);
                    MoveToEx(memDC, x1, y1, nullptr);
                    LineTo(memDC, x2, y2);
                }
            }
        }
        SelectObject(memDC, (HPEN)GetStockObject(NULL_PEN));
        for (const auto& p : m_particles) {
            int px = static_cast<int>(p.x * w);
            int py = static_cast<int>(p.y * h);
            int r = static_cast<int>(p.r);
            Ellipse(memDC, px - r, py - r, px + r, py + r);
        }
        SelectObject(memDC, oP);
        SelectObject(memDC, oB);
        DeleteObject(hLinePen);
        DeleteObject(hDotBr);
    } else if (m_backdropStyle == BackdropStyle::FaultyTerminal) {
        // CRT scanlines + retro glitch bars
        HPEN hScan = CreatePen(PS_SOLID, 1, RGB(accR / 6, accG / 6, accB / 6));
        HPEN oP = (HPEN)SelectObject(memDC, hScan);
        for (int y = 0; y < h; y += 4) {
            MoveToEx(memDC, 0, y, nullptr);
            LineTo(memDC, w, y);
        }
        SelectObject(memDC, oP);
        DeleteObject(hScan);

        int glitchY = static_cast<int>((std::sin(m_animTime * 3.7) * 0.5 + 0.5) * h);
        HBRUSH hGlitch = CreateSolidBrush(RGB(accR / 4, accG / 4, accB / 4));
        RECT rcG = { 0, glitchY, w, glitchY + 3 };
        FillRect(memDC, &rcG, hGlitch);
        DeleteObject(hGlitch);

        HFONT hTerm = CreateFontW(-13, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
        HFONT oF = (HFONT)SelectObject(memDC, hTerm);
        SetBkMode(memDC, TRANSPARENT);
        SetTextColor(memDC, RGB(accR / 2, accG / 2, accB / 2));
        TextOutW(memDC, 24, 24, L"HYLER://SYS.CRT [SIGNAL STANDBY]", 32);
        TextOutW(memDC, 24, 44, L"> DROP MEDIA OR PRESS CTRL+O / CTRL+N_", 38);
        SelectObject(memDC, oF);
        DeleteObject(hTerm);
    } else if (m_backdropStyle == BackdropStyle::GridMotion) {
        // Gliding matrix lattice
        int step = 48;
        int offX = static_cast<int>(m_animTime * 28.0) % step;
        int offY = static_cast<int>(m_animTime * 18.0) % step;
        int mouseShiftX = (m_mousePos.x - w / 2) / 24;
        int mouseShiftY = (m_mousePos.y - h / 2) / 24;

        HPEN hGridPen = CreatePen(PS_SOLID, 1, RGB(accR / 4, accG / 4, accB / 4));
        HPEN oP = (HPEN)SelectObject(memDC, hGridPen);
        for (int x = (offX + mouseShiftX) % step - step; x < w; x += step) {
            MoveToEx(memDC, x, 0, nullptr);
            LineTo(memDC, x, h);
        }
        for (int y = (offY + mouseShiftY) % step - step; y < h; y += step) {
            MoveToEx(memDC, 0, y, nullptr);
            LineTo(memDC, w, y);
        }
        SelectObject(memDC, oP);
        DeleteObject(hGridPen);
    }

    // Center Hyler Emblem / Filmstrip card
    int cx = w / 2;
    int cy = h / 2;
    int fW = 112;
    int fH = 82;
    RECT rcFilm = { cx - fW / 2, cy - fH / 2, cx + fW / 2, cy + fH / 2 };
    HBRUSH hFilmBr = CreateSolidBrush(Theme::PanelBg);
    HPEN hFilmPen = CreatePen(PS_SOLID, 1, accCol);
    HPEN oP = (HPEN)SelectObject(memDC, hFilmPen);
    HBRUSH oB = (HBRUSH)SelectObject(memDC, hFilmBr);
    RoundRect(memDC, rcFilm.left, rcFilm.top, rcFilm.right, rcFilm.bottom, 14, 14);

    // Perforations
    HBRUSH hPerfBr = CreateSolidBrush(bgCol);
    SelectObject(memDC, (HPEN)GetStockObject(NULL_PEN));
    SelectObject(memDC, hPerfBr);
    for (int i = -1; i <= 1; ++i) {
        int py = cy + i * 16 - 5;
        Rectangle(memDC, rcFilm.left + 6, py, rcFilm.left + 14, py + 10);
        Rectangle(memDC, rcFilm.right - 14, py, rcFilm.right - 6, py + 10);
    }

    // Center Play triangle
    POINT pts[3];
    pts[0] = { cx - 7, cy - 13 };
    pts[1] = { cx - 7, cy + 13 };
    pts[2] = { cx + 13, cy };
    HBRUSH hTriBr = CreateSolidBrush(accCol);
    SelectObject(memDC, hTriBr);
    Polygon(memDC, pts, 3);

    // Subtle hint below card
    HFONT hHint = CreateFontW(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::brandFontName());
    HFONT oF = (HFONT)SelectObject(memDC, hHint);
    SetBkMode(memDC, TRANSPARENT);
    SetTextColor(memDC, Theme::TextSecondary);
    RECT rcHint = { cx - 220, rcFilm.bottom + 14, cx + 220, rcFilm.bottom + 38 };
    DrawTextW(memDC, L"HYLER  •  DROP MEDIA OR CLICK FILE / URL", -1, &rcHint, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    SelectObject(memDC, oF);
    DeleteObject(hHint);
    SelectObject(memDC, oP);
    SelectObject(memDC, oB);
    DeleteObject(hFilmPen);
    DeleteObject(hFilmBr);
    DeleteObject(hPerfBr);
    DeleteObject(hTriBr);

    BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);
}

LRESULT CALLBACK VideoWidget::WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    VideoWidget* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<VideoWidget*>(cs->lpCreateParams);
        SetWindowLongPtrW(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<VideoWidget*>(GetWindowLongPtrW(hWnd, GWLP_USERDATA));
    }

    if (!self) {
        return DefWindowProcW(hWnd, msg, wParam, lParam);
    }

    switch (msg) {
        case WM_TIMER: {
            if (wParam == BACKDROP_ANIM_TIMER && !self->m_hasMedia) {
                double step = (Theme::g_motion == Theme::MotionProfile::Showcase) ? 0.04 : 0.03;
                self->m_animTime += step;
                if (self->m_backdropStyle == BackdropStyle::Particles) {
                    for (auto& p : self->m_particles) {
                        p.x += p.vx;
                        p.y += p.vy;
                        if (p.x < 0.0f || p.x > 1.0f) p.vx = -p.vx;
                        if (p.y < 0.0f || p.y > 1.0f) p.vy = -p.vy;
                    }
                }
                InvalidateRect(hWnd, nullptr, FALSE);
                return 0;
            }
            break;
        }

        case WM_LBUTTONDOWN: {
            self->m_pressPos.x = LOWORD(lParam);
            self->m_pressPos.y = HIWORD(lParam);
            return 0;
        }

        case WM_LBUTTONUP: {
            int dx = abs(static_cast<int>(LOWORD(lParam)) - self->m_pressPos.x);
            int dy = abs(static_cast<int>(HIWORD(lParam)) - self->m_pressPos.y);
            if (dx < 5 && dy < 5) {
                if (self->m_onClick) {
                    self->m_onClick();
                }
            }
            return 0;
        }

        case WM_LBUTTONDBLCLK: {
            if (self->m_onDoubleClick) {
                self->m_onDoubleClick();
            }
            return 0;
        }

        case WM_MOUSEMOVE: {
            self->m_mousePos.x = LOWORD(lParam);
            self->m_mousePos.y = HIWORD(lParam);
            if (self->m_onMouseMove) {
                self->m_onMouseMove();
            }
            break;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            RECT rc;
            GetClientRect(hWnd, &rc);
            if (!self->m_hasMedia) {
                self->paintBackdrop(hdc, rc.right - rc.left, rc.bottom - rc.top);
            } else {
                HBRUSH hBlack = (HBRUSH)GetStockObject(BLACK_BRUSH);
                FillRect(hdc, &rc, hBlack);
            }
            EndPaint(hWnd, &ps);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1;
    }

    return DefWindowProcW(hWnd, msg, wParam, lParam);
}
