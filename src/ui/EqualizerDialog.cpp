#include "ui/EqualizerDialog.hpp"
#include "ui/Theme.hpp"
#include <dwmapi.h>

namespace {
constexpr const wchar_t* EQUALIZER_CLASS = L"Hyler_Equalizer";

const wchar_t* kBandFrequencies[] = {
    L"31Hz", L"63Hz", L"125Hz", L"250Hz", L"500Hz",
    L"1kHz", L"2kHz", L"4kHz", L"8kHz", L"16kHz"
};

struct EqPreset {
    const wchar_t* name;
    double preamp;
    double bands[10];
};

const EqPreset kPresets[] = {
    { L"Flat",       0.0, {  0,  0,  0,  0,  0,  0,  0,  0,  0,  0 } },
    { L"Bass Boost", 0.0, {  6,  5,  4,  2,  0,  0,  0,  0,  0,  0 } },
    { L"Vocal",      0.0, { -2, -1,  0,  2,  4,  4,  3,  1,  0, -1 } },
    { L"Rock",       0.0, {  4,  3,  1, -1, -2,  0,  2,  4,  5,  5 } },
    { L"Jazz",       0.0, {  3,  2,  1,  2, -1, -1,  0,  1,  2,  3 } },
    { L"Classical",  0.0, {  4,  3,  2,  1, -1, -1,  0,  2,  3,  4 } },
    { L"Acoustic",   0.0, {  3,  2,  1,  0,  1,  2,  2,  2,  3,  2 } },
    { L"Electronic", 0.0, {  5,  4,  2,  0, -2,  0,  2,  4,  5,  6 } },
    { L"Pop",        0.0, { -1,  1,  3,  4,  3,  1, -1, -1,  1,  2 } }
};

constexpr int ID_BTN_RESET   = 3001;
constexpr int ID_COMBO_PRESET = 3002;
constexpr int ID_SLIDER_PREAMP = 3003;
} // namespace

EqualizerDialog::EqualizerDialog()
    : m_gains(10, 0.0) {
    m_hBgBrush = CreateSolidBrush(Theme::BgDark);
    m_hPanelBrush = CreateSolidBrush(Theme::PanelBg);
}

EqualizerDialog::~EqualizerDialog() {
    hide();
    if (m_hFont) { DeleteObject(m_hFont); m_hFont = nullptr; }
    if (m_hBgBrush) { DeleteObject(m_hBgBrush); m_hBgBrush = nullptr; }
    if (m_hPanelBrush) { DeleteObject(m_hPanelBrush); m_hPanelBrush = nullptr; }
}

bool EqualizerDialog::isVisible() const {
    return m_hWnd && IsWindowVisible(m_hWnd);
}

void EqualizerDialog::hide() {
    if (m_hWnd) {
        DestroyWindow(m_hWnd);
        m_hWnd = nullptr;
    }
}

void EqualizerDialog::refreshTheme() {
    if (m_hBgBrush) DeleteObject(m_hBgBrush);
    if (m_hPanelBrush) DeleteObject(m_hPanelBrush);
    m_hBgBrush = CreateSolidBrush(Theme::BgDark);
    m_hPanelBrush = CreateSolidBrush(Theme::PanelBg);
    if (m_hWnd) {
        BOOL darkMode = Theme::isLightTheme() ? FALSE : TRUE;
        DwmSetWindowAttribute(m_hWnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &darkMode, sizeof(darkMode));
        COLORREF capCol = Theme::BgDark;
        DwmSetWindowAttribute(m_hWnd, 35, &capCol, sizeof(capCol));
        COLORREF txtCol = Theme::TextPrimary;
        DwmSetWindowAttribute(m_hWnd, 36, &txtCol, sizeof(txtCol));
        COLORREF borderCol = Theme::NeonPink;
        DwmSetWindowAttribute(m_hWnd, 34, &borderCol, sizeof(borderCol));
        InvalidateRect(m_hWnd, nullptr, TRUE);
    }
}

bool EqualizerDialog::show(HWND parentHwnd) {
    m_parentHwnd = parentHwnd;

    if (m_hWnd) {
        ShowWindow(m_hWnd, SW_SHOW);
        SetForegroundWindow(m_hWnd);
        return true;
    }

    static bool classRegistered = false;
    if (!classRegistered) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(WNDCLASSEXW);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = EqualizerDialog::WndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.hbrBackground = nullptr;
        wc.lpszClassName = EQUALIZER_CLASS;
        if (!RegisterClassExW(&wc)) {
            return false;
        }
        classRegistered = true;
    }

    RECT rcParent = {};
    if (parentHwnd) GetWindowRect(parentHwnd, &rcParent);
    int dlgW = 630;
    int dlgH = 355;
    int x = rcParent.left + (rcParent.right - rcParent.left - dlgW) / 2;
    int y = rcParent.top + (rcParent.bottom - rcParent.top - dlgH) / 2;

    m_hWnd = CreateWindowExW(
        WS_EX_DLGMODALFRAME,
        EQUALIZER_CLASS,
        L"Audio Equalizer // Hyler",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, dlgW, dlgH,
        parentHwnd,
        nullptr,
        GetModuleHandleW(nullptr),
        this
    );

    if (!m_hWnd) return false;

    refreshTheme();
    createControls();
    return true;
}

void EqualizerDialog::createControls() {
    if (m_hFont) DeleteObject(m_hFont);
    m_hFont = CreateFontW(
        -11, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::uiFontName()
    );

    HINSTANCE hInst = GetModuleHandleW(nullptr);
    int startX = 90;
    int colW = 50;
    int sliderH = 180;
    int startY = 32;

    m_sliders.clear();
    m_labels.clear();

    // Preamp slider on far left
    m_preampSlider = CreateWindowExW(
        0, TRACKBAR_CLASSW, L"",
        WS_CHILD | WS_VISIBLE | TBS_VERT | TBS_AUTOTICKS,
        24 + 8, startY, 34, sliderH,
        m_hWnd, (HMENU)(INT_PTR)ID_SLIDER_PREAMP, hInst, nullptr
    );
    SendMessageW(m_preampSlider, TBM_SETRANGE, TRUE, MAKELPARAM(0, 24));
    SendMessageW(m_preampSlider, TBM_SETTICFREQ, 3, 0);
    SendMessageW(m_preampSlider, TBM_SETPOS, TRUE, 12 - static_cast<int>(m_preamp));

    m_preampLabel = CreateWindowExW(
        0, L"STATIC", L"PREAMP",
        WS_CHILD | WS_VISIBLE | SS_CENTER,
        20, startY + sliderH + 10, 56, 20,
        m_hWnd, nullptr, hInst, nullptr
    );
    if (m_hFont) SendMessageW(m_preampLabel, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    // 10 frequency bands
    for (int i = 0; i < 10; ++i) {
        int x = startX + i * colW;
        HWND hSlider = CreateWindowExW(
            0, TRACKBAR_CLASSW, L"",
            WS_CHILD | WS_VISIBLE | TBS_VERT | TBS_AUTOTICKS,
            x + 8, startY, 34, sliderH,
            m_hWnd, (HMENU)(INT_PTR)(4000 + i), hInst, nullptr
        );
        SendMessageW(hSlider, TBM_SETRANGE, TRUE, MAKELPARAM(0, 24));
        SendMessageW(hSlider, TBM_SETTICFREQ, 3, 0);
        SendMessageW(hSlider, TBM_SETPOS, TRUE, 12 - static_cast<int>(m_gains[i]));
        m_sliders.push_back(hSlider);

        HWND hLabel = CreateWindowExW(
            0, L"STATIC", kBandFrequencies[i],
            WS_CHILD | WS_VISIBLE | SS_CENTER,
            x, startY + sliderH + 10, colW, 20,
            m_hWnd, nullptr, hInst, nullptr
        );
        if (m_hFont) SendMessageW(hLabel, WM_SETFONT, (WPARAM)m_hFont, TRUE);
        m_labels.push_back(hLabel);
    }

    // Presets dropdown + Reset button
    HWND lblPreset = CreateWindowExW(
        0, L"STATIC", L"PRESET:",
        WS_CHILD | WS_VISIBLE,
        24, startY + sliderH + 46, 54, 22,
        m_hWnd, nullptr, hInst, nullptr
    );
    if (m_hFont) SendMessageW(lblPreset, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    m_comboPreset = CreateWindowExW(
        0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
        84, startY + sliderH + 42, 180, 220,
        m_hWnd, (HMENU)(INT_PTR)ID_COMBO_PRESET, hInst, nullptr
    );
    if (m_hFont) SendMessageW(m_comboPreset, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    for (const auto& p : kPresets) {
        SendMessageW(m_comboPreset, CB_ADDSTRING, 0, (LPARAM)p.name);
    }
    SendMessageW(m_comboPreset, CB_SETCURSEL, 0, 0);

    m_btnReset = CreateWindowExW(
        0, L"BUTTON", L"FLAT / RESET",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        startX + 10 * colW - 120, startY + sliderH + 40, 120, 32,
        m_hWnd, (HMENU)(INT_PTR)ID_BTN_RESET, hInst, nullptr
    );
}

void EqualizerDialog::setBandGains(const std::vector<double>& gains) {
    m_gains = gains;
    while (m_gains.size() < 10) m_gains.push_back(0.0);
    for (size_t i = 0; i < m_sliders.size() && i < m_gains.size(); ++i) {
        int pos = 12 - static_cast<int>(m_gains[i]);
        SendMessageW(m_sliders[i], TBM_SETPOS, TRUE, pos);
    }
}

void EqualizerDialog::setPreamp(double db) {
    m_preamp = db;
    if (m_preampSlider) {
        SendMessageW(m_preampSlider, TBM_SETPOS, TRUE, 12 - static_cast<int>(m_preamp));
    }
}

void EqualizerDialog::applyPreset(int presetIdx) {
    int count = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));
    if (presetIdx < 0 || presetIdx >= count) return;
    m_preamp = kPresets[presetIdx].preamp;
    if (m_preampSlider) {
        SendMessageW(m_preampSlider, TBM_SETPOS, TRUE, 12 - static_cast<int>(m_preamp));
    }
    for (int i = 0; i < 10; ++i) {
        m_gains[i] = kPresets[presetIdx].bands[i];
        if (i < static_cast<int>(m_sliders.size())) {
            SendMessageW(m_sliders[i], TBM_SETPOS, TRUE, 12 - static_cast<int>(m_gains[i]));
        }
    }
    if (m_onAllChanged) {
        m_onAllChanged(m_preamp, m_gains);
    }
}

LRESULT CALLBACK EqualizerDialog::WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    EqualizerDialog* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<EqualizerDialog*>(cs->lpCreateParams);
        SetWindowLongPtrW(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<EqualizerDialog*>(GetWindowLongPtrW(hWnd, GWLP_USERDATA));
    }

    if (!self) {
        return DefWindowProcW(hWnd, msg, wParam, lParam);
    }

    switch (msg) {
        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            RECT rc;
            GetClientRect(hWnd, &rc);
            FillRect(hdc, &rc, self->m_hBgBrush);

            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, Theme::TextSecondary);
            if (self->m_hFont) SelectObject(hdc, self->m_hFont);

            TextOutW(hdc, 10, 32, L"+12dB", 5);
            TextOutW(hdc, 10, 114, L"  0dB", 5);
            TextOutW(hdc, 10, 198, L"-12dB", 5);

            EndPaint(hWnd, &ps);
            return 0;
        }

        case WM_CTLCOLORSTATIC: {
            HDC hdc = (HDC)wParam;
            HWND hCtrl = (HWND)lParam;
            SetTextColor(hdc, (hCtrl == self->m_preampLabel) ? Theme::NeonPink : Theme::TextPrimary);
            SetBkColor(hdc, Theme::BgDark);
            return reinterpret_cast<LRESULT>(self->m_hBgBrush);
        }

        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLOREDIT: {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, Theme::TextPrimary);
            SetBkColor(hdc, Theme::PanelBg);
            return reinterpret_cast<LRESULT>(self->m_hPanelBrush);
        }

        case WM_DRAWITEM: {
            auto* dis = reinterpret_cast<LPDRAWITEMSTRUCT>(lParam);
            if (dis && dis->CtlID == ID_BTN_RESET) {
                bool isPressed = (dis->itemState & ODS_SELECTED) != 0;
                COLORREF fill = isPressed ? Theme::ButtonBgActive : Theme::ButtonBg;
                COLORREF border = Theme::NeonPink;

                HBRUSH hBr = CreateSolidBrush(fill);
                HPEN hPen = CreatePen(PS_SOLID, 1, border);
                HPEN oP = (HPEN)SelectObject(dis->hDC, hPen);
                HBRUSH oB = (HBRUSH)SelectObject(dis->hDC, hBr);

                RoundRect(dis->hDC, dis->rcItem.left, dis->rcItem.top, dis->rcItem.right, dis->rcItem.bottom, 8, 8);

                SelectObject(dis->hDC, oP);
                SelectObject(dis->hDC, oB);
                DeleteObject(hPen);
                DeleteObject(hBr);

                SetBkMode(dis->hDC, TRANSPARENT);
                SetTextColor(dis->hDC, isPressed ? Theme::TextPrimary : Theme::NeonPink);
                if (self->m_hFont) SelectObject(dis->hDC, self->m_hFont);
                DrawTextW(dis->hDC, L"FLAT / RESET", -1, &dis->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                return TRUE;
            }
            break;
        }

        case WM_VSCROLL: {
            HWND hSlider = reinterpret_cast<HWND>(lParam);
            if (hSlider == self->m_preampSlider) {
                int pos = static_cast<int>(SendMessageW(hSlider, TBM_GETPOS, 0, 0));
                self->m_preamp = static_cast<double>(12 - pos);
                if (self->m_onPreampChanged) self->m_onPreampChanged(self->m_preamp);
                return 0;
            }
            for (int i = 0; i < static_cast<int>(self->m_sliders.size()); ++i) {
                if (self->m_sliders[i] == hSlider) {
                    int pos = static_cast<int>(SendMessageW(hSlider, TBM_GETPOS, 0, 0));
                    double gain = static_cast<double>(12 - pos);
                    self->m_gains[i] = gain;
                    if (self->m_onBandGainChanged) {
                        self->m_onBandGainChanged(i, gain);
                    }
                    break;
                }
            }
            return 0;
        }

        case WM_COMMAND: {
            int id = LOWORD(wParam);
            int code = HIWORD(wParam);
            if (id == ID_COMBO_PRESET && code == CBN_SELCHANGE) {
                int sel = static_cast<int>(SendMessageW(self->m_comboPreset, CB_GETCURSEL, 0, 0));
                self->applyPreset(sel);
                return 0;
            } else if (id == ID_BTN_RESET) {
                self->applyPreset(0);
                if (self->m_comboPreset) SendMessageW(self->m_comboPreset, CB_SETCURSEL, 0, 0);
                if (self->m_onReset) {
                    self->m_onReset();
                }
                return 0;
            }
            break;
        }

        case WM_CLOSE:
            self->hide();
            return 0;

        case WM_DESTROY:
            self->m_hWnd = nullptr;
            break;
    }

    return DefWindowProcW(hWnd, msg, wParam, lParam);
}
