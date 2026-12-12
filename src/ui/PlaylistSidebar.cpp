#include "ui/PlaylistSidebar.hpp"
#include "ui/Theme.hpp"
#include <commctrl.h>
#include <algorithm>

namespace {
constexpr const wchar_t* PLAYLIST_SIDEBAR_CLASS = L"Hyler_PlaylistSidebar";
constexpr int ID_SIDEBAR_COMBO   = 8500;
constexpr int ID_SIDEBAR_SEARCH  = 8501;
constexpr int ID_SIDEBAR_LIST    = 8502;
constexpr int ID_SIDEBAR_ADD     = 8503;
constexpr int ID_SIDEBAR_REM     = 8504;
constexpr int ID_SIDEBAR_CLEAR   = 8505;
constexpr int ID_SIDEBAR_NEW_PL  = 8506;
constexpr int ID_SIDEBAR_DEL_PL  = 8507;
constexpr int ID_SIDEBAR_YT      = 8508;

std::wstring toWide(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (len <= 0) return L"";
    std::wstring r(len - 1, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &r[0], len);
    return r;
}
} // namespace

PlaylistSidebar::PlaylistSidebar() = default;

PlaylistSidebar::~PlaylistSidebar() {
    if (m_hFont) DeleteObject(m_hFont);
    if (m_hTitleFont) DeleteObject(m_hTitleFont);
    if (m_hBgBrush) DeleteObject(m_hBgBrush);
    if (m_hPanelBrush) DeleteObject(m_hPanelBrush);
    if (m_hWnd) {
        DestroyWindow(m_hWnd);
        m_hWnd = nullptr;
    }
}

bool PlaylistSidebar::create(HWND parentHwnd, int x, int y, int width, int height) {
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(WNDCLASSEXW);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = PlaylistSidebar::WndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.lpszClassName = PLAYLIST_SIDEBAR_CLASS;
        if (!RegisterClassExW(&wc)) return false;
        registered = true;
    }

    m_hBgBrush = CreateSolidBrush(Theme::BgDark);
    m_hPanelBrush = CreateSolidBrush(Theme::PanelBg);
    m_hFont = CreateFontW(-12, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                          CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::uiFontName());
    m_hTitleFont = CreateFontW(-13, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::brandFontName());

    m_hWnd = CreateWindowExW(
        0, PLAYLIST_SIDEBAR_CLASS, L"",
        WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        x, y, width, height, parentHwnd, nullptr, GetModuleHandleW(nullptr), this
    );
    if (!m_hWnd) return false;

    HINSTANCE hInst = GetModuleHandleW(nullptr);
    m_hPlaylistCombo = CreateWindowExW(0, L"COMBOBOX", L"",
                                       WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
                                       12, 34, 142, 220, m_hWnd, (HMENU)(INT_PTR)ID_SIDEBAR_COMBO, hInst, nullptr);
    m_hBtnNewPl = CreateWindowExW(0, L"BUTTON", L"NEW", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                  160, 34, 52, 26, m_hWnd, (HMENU)(INT_PTR)ID_SIDEBAR_NEW_PL, hInst, nullptr);
    m_hBtnDelPl = CreateWindowExW(0, L"BUTTON", L"DEL", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                  216, 34, 52, 26, m_hWnd, (HMENU)(INT_PTR)ID_SIDEBAR_DEL_PL, hInst, nullptr);

    m_hSearchEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                    WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                    12, 66, width - 24, 26, m_hWnd, (HMENU)(INT_PTR)ID_SIDEBAR_SEARCH, hInst, nullptr);
    SendMessageW(m_hSearchEdit, EM_SETCUEBANNER, TRUE, (LPARAM)L"Filter playlist...");

    m_hListBox = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
                                 WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY,
                                 12, 98, width - 24, std::max(40, height - 180), m_hWnd, (HMENU)(INT_PTR)ID_SIDEBAR_LIST, hInst, nullptr);

    m_hBtnImportYt = CreateWindowExW(0, L"BUTTON", L"IMPORT YOUTUBE PLAYLIST", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                     12, height - 74, width - 24, 28, m_hWnd, (HMENU)(INT_PTR)ID_SIDEBAR_YT, hInst, nullptr);

    m_hBtnAdd = CreateWindowExW(0, L"BUTTON", L"+ ADD", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                12, height - 40, 80, 30, m_hWnd, (HMENU)(INT_PTR)ID_SIDEBAR_ADD, hInst, nullptr);
    m_hBtnRemove = CreateWindowExW(0, L"BUTTON", L"REMOVE", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                   98, height - 40, 84, 30, m_hWnd, (HMENU)(INT_PTR)ID_SIDEBAR_REM, hInst, nullptr);
    m_hBtnClear = CreateWindowExW(0, L"BUTTON", L"CLEAR", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                  190, height - 40, 80, 30, m_hWnd, (HMENU)(INT_PTR)ID_SIDEBAR_CLEAR, hInst, nullptr);

    SendMessageW(m_hPlaylistCombo, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    SendMessageW(m_hBtnNewPl, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    SendMessageW(m_hBtnDelPl, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    SendMessageW(m_hSearchEdit, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    SendMessageW(m_hListBox, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    SendMessageW(m_hBtnImportYt, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    SendMessageW(m_hBtnAdd, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    SendMessageW(m_hBtnRemove, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    SendMessageW(m_hBtnClear, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    return true;
}

void PlaylistSidebar::setBounds(int x, int y, int width, int height) {
    if (!m_hWnd) return;
    SetWindowPos(m_hWnd, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
    layoutChildren(width, height);
}

void PlaylistSidebar::layoutChildren(int w, int h) {
    if (m_hPlaylistCombo) SetWindowPos(m_hPlaylistCombo, nullptr, 12, 34, std::max(80, w - 138), 220, SWP_NOZORDER);
    if (m_hBtnNewPl) SetWindowPos(m_hBtnNewPl, nullptr, w - 120, 34, 52, 26, SWP_NOZORDER);
    if (m_hBtnDelPl) SetWindowPos(m_hBtnDelPl, nullptr, w - 64, 34, 52, 26, SWP_NOZORDER);

    if (m_hSearchEdit) SetWindowPos(m_hSearchEdit, nullptr, 12, 66, w - 24, 26, SWP_NOZORDER);
    if (m_hListBox) SetWindowPos(m_hListBox, nullptr, 12, 98, w - 24, std::max(40, h - 180), SWP_NOZORDER);

    if (m_hBtnImportYt) SetWindowPos(m_hBtnImportYt, nullptr, 12, h - 74, w - 24, 28, SWP_NOZORDER);

    int btnY = h - 40;
    int bw = (w - 36) / 3;
    if (m_hBtnAdd) SetWindowPos(m_hBtnAdd, nullptr, 12, btnY, bw, 30, SWP_NOZORDER);
    if (m_hBtnRemove) SetWindowPos(m_hBtnRemove, nullptr, 12 + bw + 6, btnY, bw, 30, SWP_NOZORDER);
    if (m_hBtnClear) SetWindowPos(m_hBtnClear, nullptr, 12 + (bw + 6) * 2, btnY, bw, 30, SWP_NOZORDER);
}

void PlaylistSidebar::show(bool visible) {
    m_visible = visible;
    if (m_hWnd) {
        ShowWindow(m_hWnd, visible ? SW_SHOW : SW_HIDE);
    }
}

void PlaylistSidebar::refreshTheme() {
    if (m_hBgBrush) DeleteObject(m_hBgBrush);
    if (m_hPanelBrush) DeleteObject(m_hPanelBrush);
    m_hBgBrush = CreateSolidBrush(Theme::BgDark);
    m_hPanelBrush = CreateSolidBrush(Theme::PanelBg);
    if (m_hWnd) {
        InvalidateRect(m_hWnd, nullptr, TRUE);
        if (m_hPlaylistCombo) InvalidateRect(m_hPlaylistCombo, nullptr, TRUE);
        if (m_hBtnNewPl) InvalidateRect(m_hBtnNewPl, nullptr, TRUE);
        if (m_hBtnDelPl) InvalidateRect(m_hBtnDelPl, nullptr, TRUE);
        if (m_hSearchEdit) InvalidateRect(m_hSearchEdit, nullptr, TRUE);
        if (m_hListBox) InvalidateRect(m_hListBox, nullptr, TRUE);
        if (m_hBtnImportYt) InvalidateRect(m_hBtnImportYt, nullptr, TRUE);
        if (m_hBtnAdd) InvalidateRect(m_hBtnAdd, nullptr, TRUE);
        if (m_hBtnRemove) InvalidateRect(m_hBtnRemove, nullptr, TRUE);
        if (m_hBtnClear) InvalidateRect(m_hBtnClear, nullptr, TRUE);
    }
}

void PlaylistSidebar::setPlaylistNames(const std::vector<std::string>& names, const std::string& activeName) {
    m_playlistNames = names;
    if (!m_hPlaylistCombo) return;
    SendMessageW(m_hPlaylistCombo, CB_RESETCONTENT, 0, 0);
    int selIdx = 0;
    for (int i = 0; i < static_cast<int>(names.size()); ++i) {
        SendMessageW(m_hPlaylistCombo, CB_ADDSTRING, 0, (LPARAM)toWide(names[i]).c_str());
        if (names[i] == activeName) selIdx = i;
    }
    if (!names.empty()) {
        SendMessageW(m_hPlaylistCombo, CB_SETCURSEL, selIdx, 0);
    }
}

void PlaylistSidebar::syncFromModel(const PlaylistModel& model) {
    m_allEntries.clear();
    int count = model.rowCount();
    int cur = model.currentIndex();
    for (int i = 0; i < count; ++i) {
        const PlaylistItem* item = model.getItem(i);
        if (!item) continue;
        std::wstring prefix = (i == cur) ? L"▶ " : (std::to_wstring(i + 1) + L". ");
        m_allEntries.push_back({ i, prefix + toWide(item->title), i == cur });
    }
    applyFilter();
    if (m_hWnd) {
        RECT rcHdr = { 0, 0, getWidth(), 32 };
        InvalidateRect(m_hWnd, &rcHdr, FALSE);
    }
}

void PlaylistSidebar::applyFilter() {
    if (!m_hListBox) return;
    wchar_t filterBuf[256] = {};
    if (m_hSearchEdit) GetWindowTextW(m_hSearchEdit, filterBuf, 256);
    std::wstring q(filterBuf);
    for (auto& c : q) c = towlower(c);

    m_filteredEntries.clear();
    SendMessageW(m_hListBox, LB_RESETCONTENT, 0, 0);

    for (const auto& e : m_allEntries) {
        if (!q.empty()) {
            std::wstring low = e.display;
            for (auto& c : low) c = towlower(c);
            if (low.find(q) == std::wstring::npos) continue;
        }
        m_filteredEntries.push_back(e);
        int idx = static_cast<int>(SendMessageW(m_hListBox, LB_ADDSTRING, 0, (LPARAM)e.display.c_str()));
        if (e.isCurrent) {
            SendMessageW(m_hListBox, LB_SETCURSEL, idx, 0);
        }
    }
}

LRESULT CALLBACK PlaylistSidebar::WndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp) {
    PlaylistSidebar* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<PlaylistSidebar*>(cs->lpCreateParams);
        SetWindowLongPtrW(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<PlaylistSidebar*>(GetWindowLongPtrW(hWnd, GWLP_USERDATA));
    }
    if (!self) return DefWindowProcW(hWnd, msg, wp, lp);

    switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            RECT rc;
            GetClientRect(hWnd, &rc);
            FillRect(hdc, &rc, self->m_hBgBrush);

            HPEN hPen = CreatePen(PS_SOLID, 1, Theme::BorderSubtle);
            HPEN oP = (HPEN)SelectObject(hdc, hPen);
            MoveToEx(hdc, 0, 0, nullptr);
            LineTo(hdc, 0, rc.bottom);
            SelectObject(hdc, oP);
            DeleteObject(hPen);

            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, Theme::NeonPink);
            HFONT oF = (HFONT)SelectObject(hdc, self->m_hTitleFont);
            RECT rcHdr = { 12, 6, rc.right - 12, 30 };
            std::wstring hdr = L"PLAYLISTS (" + std::to_wstring(self->m_allEntries.size()) + L" TRACKS)";
            DrawTextW(hdc, hdr.c_str(), -1, &rcHdr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            SelectObject(hdc, oF);
            EndPaint(hWnd, &ps);
            return 0;
        }

        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC hdc = (HDC)wp;
            SetTextColor(hdc, Theme::TextPrimary);
            SetBkColor(hdc, Theme::PanelBg);
            return (LRESULT)self->m_hPanelBrush;
        }

        case WM_DRAWITEM: {
            auto* dis = reinterpret_cast<LPDRAWITEMSTRUCT>(lp);
            if (dis && dis->CtlType == ODT_BUTTON) {
                bool isPressed = (dis->itemState & ODS_SELECTED) != 0;
                COLORREF bg = isPressed ? Theme::ButtonBgActive : Theme::ButtonBg;
                COLORREF bd = Theme::NeonPink;
                COLORREF tx = isPressed ? Theme::TextPrimary : Theme::NeonPink;
                HBRUSH hBr = CreateSolidBrush(bg);
                HPEN hPn = CreatePen(PS_SOLID, 1, bd);
                HGDIOBJ oB = SelectObject(dis->hDC, hBr);
                HGDIOBJ oP = SelectObject(dis->hDC, hPn);
                RoundRect(dis->hDC, dis->rcItem.left, dis->rcItem.top, dis->rcItem.right, dis->rcItem.bottom, 8, 8);
                SelectObject(dis->hDC, oP);
                SelectObject(dis->hDC, oB);
                DeleteObject(hPn);
                DeleteObject(hBr);
                wchar_t txt[64] = {};
                GetWindowTextW(dis->hwndItem, txt, 64);
                SetBkMode(dis->hDC, TRANSPARENT);
                SetTextColor(dis->hDC, tx);
                SelectObject(dis->hDC, self->m_hFont);
                DrawTextW(dis->hDC, txt, -1, &dis->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                return TRUE;
            }
            break;
        }

        case WM_COMMAND: {
            int id = LOWORD(wp);
            int code = HIWORD(wp);
            if (id == ID_SIDEBAR_COMBO && code == CBN_SELCHANGE) {
                int sel = static_cast<int>(SendMessageW(self->m_hPlaylistCombo, CB_GETCURSEL, 0, 0));
                if (sel >= 0 && sel < static_cast<int>(self->m_playlistNames.size())) {
                    if (self->m_onSelectPlaylist) self->m_onSelectPlaylist(self->m_playlistNames[sel]);
                }
                return 0;
            } else if (id == ID_SIDEBAR_NEW_PL) {
                if (self->m_onNewPlaylist) self->m_onNewPlaylist();
                return 0;
            } else if (id == ID_SIDEBAR_DEL_PL) {
                if (self->m_onDeletePlaylist) self->m_onDeletePlaylist();
                return 0;
            } else if (id == ID_SIDEBAR_YT) {
                if (self->m_onImportYouTube) self->m_onImportYouTube();
                return 0;
            } else if (id == ID_SIDEBAR_SEARCH && code == EN_CHANGE) {
                self->applyFilter();
                return 0;
            } else if (id == ID_SIDEBAR_LIST && code == LBN_DBLCLK) {
                int sel = static_cast<int>(SendMessageW(self->m_hListBox, LB_GETCURSEL, 0, 0));
                if (sel >= 0 && sel < static_cast<int>(self->m_filteredEntries.size())) {
                    if (self->m_onPlayIndex) self->m_onPlayIndex(self->m_filteredEntries[sel].modelIndex);
                }
                return 0;
            } else if (id == ID_SIDEBAR_ADD) {
                if (self->m_onAddFiles) self->m_onAddFiles();
                return 0;
            } else if (id == ID_SIDEBAR_REM) {
                int sel = static_cast<int>(SendMessageW(self->m_hListBox, LB_GETCURSEL, 0, 0));
                if (sel >= 0 && sel < static_cast<int>(self->m_filteredEntries.size())) {
                    if (self->m_onRemoveIndex) self->m_onRemoveIndex(self->m_filteredEntries[sel].modelIndex);
                }
                return 0;
            } else if (id == ID_SIDEBAR_CLEAR) {
                if (self->m_onClearAll) self->m_onClearAll();
                return 0;
            }
            break;
        }
    }
    return DefWindowProcW(hWnd, msg, wp, lp);
}
