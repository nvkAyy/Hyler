#include "ui/MainWindow.hpp"
#include "ui/MainWindowHelpers.hpp"
#include "ui/Theme.hpp"
#include "core/SettingsManager.hpp"
#include <dwmapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commdlg.h>
#include <algorithm>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <vector>

namespace fs = std::filesystem;
using namespace HylerUi;

namespace {
constexpr int ID_EDIT_URL      = 6001;
constexpr int ID_BTN_URL_OK    = 6002;
constexpr int ID_BTN_URL_CANCEL = 6003;
constexpr int ID_LIST_URL      = 6004;
constexpr int ID_BTN_URL_CLEAR = 6005;

constexpr int ID_EDIT_FILE       = 6101;
constexpr int ID_BTN_FILE_OK     = 6102;
constexpr int ID_BTN_FILE_CANCEL = 6103;
constexpr int ID_LIST_FILE       = 6104;
constexpr int ID_BTN_FILE_CLEAR  = 6105;
constexpr int ID_BTN_FILE_BROWSE = 6106;

void applyModalThemeChrome(HWND hDlg) {
    BOOL darkMode = Theme::isLightTheme() ? FALSE : TRUE;
    DwmSetWindowAttribute(hDlg, DWMWA_USE_IMMERSIVE_DARK_MODE, &darkMode, sizeof(darkMode));
    COLORREF capCol = Theme::BgDark;
    DwmSetWindowAttribute(hDlg, 35, &capCol, sizeof(capCol));
    COLORREF txtCol = Theme::TextPrimary;
    DwmSetWindowAttribute(hDlg, 36, &txtCol, sizeof(txtCol));
    COLORREF borderCol = Theme::NeonPink;
    DwmSetWindowAttribute(hDlg, 34, &borderCol, sizeof(borderCol));
}

bool isSupportedMediaExt(const fs::path& p) {
    std::string ext = p.extension().string();
    for (auto& c : ext) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    static const char* kExts[] = {
        ".mp4", ".mkv", ".avi", ".mov", ".webm", ".flv", ".m4v", ".wmv", ".ts", ".mpg", ".mpeg", ".mp3", ".flac", ".wav"
    };
    for (const char* e : kExts) {
        if (ext == e) return true;
    }
    return false;
}
} // namespace

void MainWindow::openFileDialog() {
    struct FileDlgData {
        std::wstring path;
        std::vector<std::string> multiFiles;
        bool confirmed{false};
        std::vector<std::string> files;
    } fileData;
    fileData.files = SettingsManager::instance().getFileHistory();

    static bool s_fileReg = false;
    if (!s_fileReg) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = [](HWND hDlg, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
            static FileDlgData* pData = nullptr;
            static HFONT hFont = nullptr;
            static HFONT hTitleFont = nullptr;
            static HBRUSH hBg = nullptr;
            static HBRUSH hListBg = nullptr;

            if (msg == WM_CREATE) {
                auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
                pData = static_cast<FileDlgData*>(cs->lpCreateParams);
                hBg = CreateSolidBrush(Theme::BgDark);
                hListBg = CreateSolidBrush(Theme::PanelBg);
                hFont = CreateFontW(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::uiFontName());
                hTitleFont = CreateFontW(-13, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                         DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                         CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::brandFontName());

                HWND lbl1 = CreateWindowExW(0, L"STATIC", L"ENTER OR BROWSE LOCAL FILE:", WS_CHILD | WS_VISIBLE,
                                            20, 16, 500, 20, hDlg, nullptr, GetModuleHandleW(nullptr), nullptr);
                HWND edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                            20, 38, 395, 28, hDlg, (HMENU)(INT_PTR)ID_EDIT_FILE, GetModuleHandleW(nullptr), nullptr);
                HWND btnBrowse = CreateWindowExW(0, L"BUTTON", L"BROWSE...", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                                 425, 38, 95, 28, hDlg, (HMENU)(INT_PTR)ID_BTN_FILE_BROWSE, GetModuleHandleW(nullptr), nullptr);

                HWND lbl2 = CreateWindowExW(0, L"STATIC", L"RECENT LOCAL FILES (CLICK TO SELECT, DBL-CLICK TO PLAY):", WS_CHILD | WS_VISIBLE,
                                            20, 76, 500, 20, hDlg, nullptr, GetModuleHandleW(nullptr), nullptr);
                HWND list = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
                                            WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY,
                                            20, 98, 500, 175, hDlg, (HMENU)(INT_PTR)ID_LIST_FILE, GetModuleHandleW(nullptr), nullptr);

                HWND btnOk = CreateWindowExW(0, L"BUTTON", L"LOAD FILE", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                             200, 286, 100, 32, hDlg, (HMENU)(INT_PTR)ID_BTN_FILE_OK, GetModuleHandleW(nullptr), nullptr);
                HWND btnClear = CreateWindowExW(0, L"BUTTON", L"CLEAR", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                               310, 286, 100, 32, hDlg, (HMENU)(INT_PTR)ID_BTN_FILE_CLEAR, GetModuleHandleW(nullptr), nullptr);
                HWND btnCancel = CreateWindowExW(0, L"BUTTON", L"CANCEL", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                                 420, 286, 100, 32, hDlg, (HMENU)(INT_PTR)ID_BTN_FILE_CANCEL, GetModuleHandleW(nullptr), nullptr);

                SendMessageW(lbl1, WM_SETFONT, (WPARAM)hTitleFont, TRUE);
                SendMessageW(edit, WM_SETFONT, (WPARAM)hFont, TRUE);
                SendMessageW(btnBrowse, WM_SETFONT, (WPARAM)hFont, TRUE);
                SendMessageW(lbl2, WM_SETFONT, (WPARAM)hTitleFont, TRUE);
                SendMessageW(list, WM_SETFONT, (WPARAM)hFont, TRUE);
                SendMessageW(btnOk, WM_SETFONT, (WPARAM)hFont, TRUE);
                SendMessageW(btnClear, WM_SETFONT, (WPARAM)hFont, TRUE);
                SendMessageW(btnCancel, WM_SETFONT, (WPARAM)hFont, TRUE);

                if (pData) {
                    for (const auto& f : pData->files) {
                        fs::path p(f);
                        std::wstring name = p.filename().wstring();
                        std::wstring dir = p.parent_path().wstring();
                        if (dir.length() > 40) dir = dir.substr(0, 37) + L"...";
                        std::wstring disp = name + L"  [" + dir + L"]";
                        SendMessageW(list, LB_ADDSTRING, 0, (LPARAM)disp.c_str());
                    }
                }

                SetFocus(edit);
                return 0;
            } else if (msg == WM_CTLCOLORSTATIC) {
                HDC hdc = (HDC)wp;
                SetTextColor(hdc, Theme::NeonPink);
                SetBkColor(hdc, Theme::BgDark);
                return (LRESULT)hBg;
            } else if (msg == WM_CTLCOLOREDIT || msg == WM_CTLCOLORLISTBOX) {
                HDC hdc = (HDC)wp;
                SetTextColor(hdc, Theme::TextPrimary);
                SetBkColor(hdc, Theme::PanelBg);
                return (LRESULT)hListBg;
            } else if (msg == WM_DRAWITEM) {
                drawCyberButton(reinterpret_cast<LPDRAWITEMSTRUCT>(lp), hFont);
                return TRUE;
            } else if (msg == WM_COMMAND) {
                int id = LOWORD(wp);
                int code = HIWORD(wp);
                if (id == ID_BTN_FILE_BROWSE) {
                    std::vector<wchar_t> buf(16384, L'\0');
                    OPENFILENAMEW ofn = {};
                    ofn.lStructSize = sizeof(OPENFILENAMEW);
                    ofn.hwndOwner = hDlg;
                    ofn.lpstrFilter = L"Media & Playlists (*.mp4;*.mkv;*.avi;*.webm;*.mov;*.wmv;*.m3u;*.m3u8)\0*.mp4;*.mkv;*.avi;*.webm;*.mov;*.flv;*.ts;*.m4v;*.wmv;*.m3u;*.m3u8\0All Files (*.*)\0*.*\0";
                    ofn.lpstrFile = buf.data();
                    ofn.nMaxFile = static_cast<DWORD>(buf.size());
                    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER | OFN_ALLOWMULTISELECT;

                    if (GetOpenFileNameW(&ofn)) {
                        const wchar_t* p = buf.data();
                        std::wstring dir(p);
                        p += dir.length() + 1;
                        if (*p == L'\0') {
                            SetDlgItemTextW(hDlg, ID_EDIT_FILE, dir.c_str());
                            if (pData) pData->multiFiles.clear();
                        } else if (pData) {
                            pData->multiFiles.clear();
                            while (*p != L'\0') {
                                std::wstring name(p);
                                pData->multiFiles.push_back(toUtf8String((fs::path(dir) / name).wstring()));
                                p += name.length() + 1;
                            }
                            if (!pData->multiFiles.empty()) {
                                pData->confirmed = true;
                                DestroyWindow(hDlg);
                                return 0;
                            }
                        }
                    }
                    return 0;
                } else if (id == ID_LIST_FILE && (code == LBN_SELCHANGE || code == LBN_DBLCLK)) {
                    HWND hList = GetDlgItem(hDlg, ID_LIST_FILE);
                    int sel = (int)SendMessageW(hList, LB_GETCURSEL, 0, 0);
                    if (sel >= 0 && pData && sel < static_cast<int>(pData->files.size())) {
                        std::wstring filePath = toWideString(pData->files[sel]);
                        SetDlgItemTextW(hDlg, ID_EDIT_FILE, filePath.c_str());
                        if (code == LBN_DBLCLK) {
                            pData->path = filePath;
                            pData->confirmed = true;
                            DestroyWindow(hDlg);
                            return 0;
                        }
                    }
                } else if (id == ID_BTN_FILE_OK || (id == ID_EDIT_FILE && code == 1)) {
                    wchar_t buf[2048] = {};
                    GetDlgItemTextW(hDlg, ID_EDIT_FILE, buf, 2048);
                    if (pData) {
                        pData->path = buf;
                        pData->confirmed = true;
                    }
                    DestroyWindow(hDlg);
                    return 0;
                } else if (id == ID_BTN_FILE_CLEAR) {
                    SettingsManager::instance().clearFileHistory();
                    if (pData) pData->files.clear();
                    SendMessageW(GetDlgItem(hDlg, ID_LIST_FILE), LB_RESETCONTENT, 0, 0);
                    return 0;
                } else if (id == ID_BTN_FILE_CANCEL) {
                    DestroyWindow(hDlg);
                    return 0;
                }
            } else if (msg == WM_KEYDOWN && wp == VK_ESCAPE) {
                DestroyWindow(hDlg);
                return 0;
            } else if (msg == WM_DESTROY) {
                if (hBg) DeleteObject(hBg);
                if (hListBg) DeleteObject(hListBg);
                if (hFont) DeleteObject(hFont);
                if (hTitleFont) DeleteObject(hTitleFont);
                HWND hParent = GetParent(hDlg);
                if (hParent) PostMessageW(hParent, WM_NULL, 0, 0);
                return 0;
            }
            return DefWindowProcW(hDlg, msg, wp, lp);
        };
        wc.lpszClassName = L"Hyler_FileDialog";
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.hbrBackground = CreateSolidBrush(Theme::BgDark);
        RegisterClassW(&wc);
        s_fileReg = true;
    }

    RECT rcMain;
    GetWindowRect(m_hWnd, &rcMain);
    int dw = 555, dh = 370;
    int dx = rcMain.left + (rcMain.right - rcMain.left - dw) / 2;
    int dy = rcMain.top + (rcMain.bottom - rcMain.top - dh) / 2;

    HWND hDlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME, L"Hyler_FileDialog", L"Open File // Hyler",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        dx, dy, dw, dh, m_hWnd, nullptr, GetModuleHandleW(nullptr), &fileData
    );
    m_hActiveModal = hDlg;
    applyModalThemeChrome(hDlg);
    EnableWindow(m_hWnd, FALSE);

    MSG msg = {};
    while (IsWindow(hDlg) && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    m_hActiveModal = nullptr;
    EnableWindow(m_hWnd, TRUE);
    SetForegroundWindow(m_hWnd);
    if (msg.message == WM_QUIT) PostQuitMessage((int)msg.wParam);

    if (fileData.confirmed) {
        if (!fileData.multiFiles.empty()) {
            playFiles(fileData.multiFiles);
        } else if (!fileData.path.empty()) {
            std::string rawPath = toUtf8String(fileData.path);
            size_t first = rawPath.find_first_not_of(" \t\r\n\"'");
            size_t last = rawPath.find_last_not_of(" \t\r\n\"'");
            if (first != std::string::npos && last != std::string::npos) {
                rawPath = rawPath.substr(first, (last - first + 1));
            }
            playFiles({ rawPath });
        }
    }
}

void MainWindow::openMultipleFilesDirect() {
    std::vector<wchar_t> buf(16384, L'\0');
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.hwndOwner = m_hWnd;
    ofn.lpstrFilter = L"Media Files (*.mp4;*.mkv;*.avi;*.webm;*.mov;*.wmv)\0*.mp4;*.mkv;*.avi;*.webm;*.mov;*.flv;*.ts;*.m4v;*.wmv\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = buf.data();
    ofn.nMaxFile = static_cast<DWORD>(buf.size());
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER | OFN_ALLOWMULTISELECT;

    if (GetOpenFileNameW(&ofn)) {
        std::vector<std::string> selected;
        const wchar_t* p = buf.data();
        std::wstring dir(p);
        p += dir.length() + 1;
        if (*p == L'\0') {
            selected.push_back(toUtf8String(dir));
        } else {
            while (*p != L'\0') {
                std::wstring name(p);
                selected.push_back(toUtf8String((fs::path(dir) / name).wstring()));
                p += name.length() + 1;
            }
        }
        if (!selected.empty()) playFiles(selected);
    }
}

void MainWindow::openFolderDialog() {
    BROWSEINFOW bi = {};
    bi.hwndOwner = m_hWnd;
    bi.lpszTitle = L"Select Folder to Queue Media Files";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return;

    wchar_t folderPath[MAX_PATH] = {};
    if (SHGetPathFromIDListW(pidl, folderPath)) {
        std::vector<std::string> found;
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator(fs::path(folderPath), ec)) {
            if (entry.is_regular_file(ec) && isSupportedMediaExt(entry.path())) {
                found.push_back(toUtf8String(entry.path().wstring()));
            }
        }
        std::sort(found.begin(), found.end());
        if (!found.empty()) {
            playFiles(found);
            if (m_osdOverlay) {
                m_osdOverlay->showToast(L"FOLDER QUEUED", L"Added " + std::to_wstring(found.size()) + L" media files", Theme::NeonPink);
            }
        } else if (m_osdOverlay) {
            m_osdOverlay->showToast(L"EMPTY FOLDER", L"No supported media files found", Theme::TextSecondary);
        }
    }
    CoTaskMemFree(pidl);
}

void MainWindow::openUrlDialog() {
    struct DlgData {
        std::wstring url;
        bool confirmed{false};
        std::vector<SettingsManager::UrlHistoryItem> items;
    } dlgData;
    dlgData.items = SettingsManager::instance().getUrlHistoryItems();

    static bool s_urlReg = false;
    if (!s_urlReg) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = [](HWND hDlg, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
            static DlgData* pData = nullptr;
            static HFONT hFont = nullptr;
            static HFONT hTitleFont = nullptr;
            static HBRUSH hBg = nullptr;
            static HBRUSH hListBg = nullptr;

            if (msg == WM_CREATE) {
                auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
                pData = static_cast<DlgData*>(cs->lpCreateParams);
                hBg = CreateSolidBrush(Theme::BgDark);
                hListBg = CreateSolidBrush(Theme::PanelBg);
                hFont = CreateFontW(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::uiFontName());
                hTitleFont = CreateFontW(-13, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                         DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                         CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::brandFontName());

                HWND lbl1 = CreateWindowExW(0, L"STATIC", L"ENTER STREAM / YOUTUBE URL:", WS_CHILD | WS_VISIBLE,
                                            20, 16, 500, 20, hDlg, nullptr, GetModuleHandleW(nullptr), nullptr);
                HWND edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                            20, 38, 500, 28, hDlg, (HMENU)(INT_PTR)ID_EDIT_URL, GetModuleHandleW(nullptr), nullptr);

                HWND lbl2 = CreateWindowExW(0, L"STATIC", L"RECENT STREAMS (CLICK TO SELECT, DBL-CLICK TO PLAY):", WS_CHILD | WS_VISIBLE,
                                            20, 76, 500, 20, hDlg, nullptr, GetModuleHandleW(nullptr), nullptr);
                HWND list = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
                                            WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOTIFY,
                                            20, 98, 500, 175, hDlg, (HMENU)(INT_PTR)ID_LIST_URL, GetModuleHandleW(nullptr), nullptr);

                HWND btnOk = CreateWindowExW(0, L"BUTTON", L"LOAD URL", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                             200, 286, 100, 32, hDlg, (HMENU)(INT_PTR)ID_BTN_URL_OK, GetModuleHandleW(nullptr), nullptr);
                HWND btnClear = CreateWindowExW(0, L"BUTTON", L"CLEAR", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                               310, 286, 100, 32, hDlg, (HMENU)(INT_PTR)ID_BTN_URL_CLEAR, GetModuleHandleW(nullptr), nullptr);
                HWND btnCancel = CreateWindowExW(0, L"BUTTON", L"CANCEL", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                                 420, 286, 100, 32, hDlg, (HMENU)(INT_PTR)ID_BTN_URL_CANCEL, GetModuleHandleW(nullptr), nullptr);

                SendMessageW(lbl1, WM_SETFONT, (WPARAM)hTitleFont, TRUE);
                SendMessageW(edit, WM_SETFONT, (WPARAM)hFont, TRUE);
                SendMessageW(lbl2, WM_SETFONT, (WPARAM)hTitleFont, TRUE);
                SendMessageW(list, WM_SETFONT, (WPARAM)hFont, TRUE);
                SendMessageW(btnOk, WM_SETFONT, (WPARAM)hFont, TRUE);
                SendMessageW(btnClear, WM_SETFONT, (WPARAM)hFont, TRUE);
                SendMessageW(btnCancel, WM_SETFONT, (WPARAM)hFont, TRUE);

                if (pData) {
                    for (const auto& u : pData->items) {
                        std::string disp = u.title.empty() ? u.url : u.title;
                        SendMessageW(list, LB_ADDSTRING, 0, (LPARAM)toWideString(disp).c_str());
                    }
                }
                SetFocus(edit);
                return 0;
            } else if (msg == WM_CTLCOLORSTATIC) {
                HDC hdc = (HDC)wp;
                SetTextColor(hdc, Theme::NeonPink);
                SetBkColor(hdc, Theme::BgDark);
                return (LRESULT)hBg;
            } else if (msg == WM_CTLCOLOREDIT || msg == WM_CTLCOLORLISTBOX) {
                HDC hdc = (HDC)wp;
                SetTextColor(hdc, Theme::TextPrimary);
                SetBkColor(hdc, Theme::PanelBg);
                return (LRESULT)hListBg;
            } else if (msg == WM_DRAWITEM) {
                drawCyberButton(reinterpret_cast<LPDRAWITEMSTRUCT>(lp), hFont);
                return TRUE;
            } else if (msg == WM_COMMAND) {
                int id = LOWORD(wp);
                int code = HIWORD(wp);
                if (id == ID_LIST_URL && (code == LBN_SELCHANGE || code == LBN_DBLCLK)) {
                    HWND hList = GetDlgItem(hDlg, ID_LIST_URL);
                    int sel = (int)SendMessageW(hList, LB_GETCURSEL, 0, 0);
                    if (sel >= 0 && pData && sel < static_cast<int>(pData->items.size())) {
                        std::wstring urlW = toWideString(pData->items[sel].url);
                        SetDlgItemTextW(hDlg, ID_EDIT_URL, urlW.c_str());
                        if (code == LBN_DBLCLK) {
                            pData->url = urlW;
                            pData->confirmed = true;
                            DestroyWindow(hDlg);
                            return 0;
                        }
                    }
                } else if (id == ID_BTN_URL_OK || (id == ID_EDIT_URL && code == 1)) {
                    wchar_t buf[2048] = {};
                    GetDlgItemTextW(hDlg, ID_EDIT_URL, buf, 2048);
                    if (pData) {
                        pData->url = buf;
                        pData->confirmed = true;
                    }
                    DestroyWindow(hDlg);
                    return 0;
                } else if (id == ID_BTN_URL_CLEAR) {
                    SettingsManager::instance().clearUrlHistory();
                    if (pData) pData->items.clear();
                    SendMessageW(GetDlgItem(hDlg, ID_LIST_URL), LB_RESETCONTENT, 0, 0);
                    return 0;
                } else if (id == ID_BTN_URL_CANCEL) {
                    DestroyWindow(hDlg);
                    return 0;
                }
            } else if (msg == WM_KEYDOWN && wp == VK_ESCAPE) {
                DestroyWindow(hDlg);
                return 0;
            } else if (msg == WM_DESTROY) {
                if (hBg) DeleteObject(hBg);
                if (hListBg) DeleteObject(hListBg);
                if (hFont) DeleteObject(hFont);
                if (hTitleFont) DeleteObject(hTitleFont);
                HWND hParent = GetParent(hDlg);
                if (hParent) PostMessageW(hParent, WM_NULL, 0, 0);
                return 0;
            }
            return DefWindowProcW(hDlg, msg, wp, lp);
        };
        wc.lpszClassName = L"Hyler_UrlDialog";
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.hbrBackground = CreateSolidBrush(Theme::BgDark);
        RegisterClassW(&wc);
        s_urlReg = true;
    }

    RECT rcMain;
    GetWindowRect(m_hWnd, &rcMain);
    int dw = 555, dh = 370;
    int dx = rcMain.left + (rcMain.right - rcMain.left - dw) / 2;
    int dy = rcMain.top + (rcMain.bottom - rcMain.top - dh) / 2;

    HWND hDlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME, L"Hyler_UrlDialog", L"Open URL // Hyler",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        dx, dy, dw, dh, m_hWnd, nullptr, GetModuleHandleW(nullptr), &dlgData
    );
    m_hActiveModal = hDlg;
    applyModalThemeChrome(hDlg);
    EnableWindow(m_hWnd, FALSE);

    MSG msg = {};
    while (IsWindow(hDlg) && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    m_hActiveModal = nullptr;
    EnableWindow(m_hWnd, TRUE);
    SetForegroundWindow(m_hWnd);
    if (msg.message == WM_QUIT) PostQuitMessage((int)msg.wParam);

    if (dlgData.confirmed && !dlgData.url.empty()) {
        std::string rawUrl = toUtf8String(dlgData.url);
        size_t first = rawUrl.find_first_not_of(" \t\r\n\"'");
        size_t last = rawUrl.find_last_not_of(" \t\r\n\"'");
        if (first != std::string::npos && last != std::string::npos) {
            rawUrl = rawUrl.substr(first, (last - first + 1));
        }
        playFiles({ rawUrl });
    }
}

void MainWindow::showScreenshotPromptDialog(const std::wstring& filename, const std::wstring& fullPath, const std::wstring& folderPath) {
    if (m_hScreenshotPrompt && IsWindow(m_hScreenshotPrompt)) {
        DestroyWindow(m_hScreenshotPrompt);
        m_hScreenshotPrompt = nullptr;
    }

    struct PromptData {
        std::wstring filename;
        std::wstring fullPath;
        std::wstring folderPath;
        HBRUSH hBg{nullptr};
        HFONT hTitleFont{nullptr};
        HFONT hBodyFont{nullptr};
        HWND lblTitle{nullptr};
        HWND lblFile{nullptr};
        HWND lblDir{nullptr};
    };

    auto* pData = new PromptData{ filename, fullPath, folderPath };

    static bool s_classRegistered = false;
    if (!s_classRegistered) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = [](HWND hDlg, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
            PromptData* data = reinterpret_cast<PromptData*>(GetWindowLongPtrW(hDlg, GWLP_USERDATA));
            switch (msg) {
                case WM_CREATE: {
                    auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
                    data = static_cast<PromptData*>(cs->lpCreateParams);
                    SetWindowLongPtrW(hDlg, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(data));

                    data->hBg = CreateSolidBrush(Theme::BgDark);
                    data->hTitleFont = CreateFontW(-14, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                                   DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                                   CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::brandFontName());
                    data->hBodyFont = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                                  DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                                  CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::uiFontName());

                    data->lblTitle = CreateWindowExW(0, L"STATIC", L"📷 SCREENSHOT CAPTURED", WS_CHILD | WS_VISIBLE,
                                                     20, 16, 420, 22, hDlg, nullptr, GetModuleHandleW(nullptr), nullptr);
                    data->lblFile = CreateWindowExW(0, L"STATIC", data->filename.c_str(), WS_CHILD | WS_VISIBLE | SS_ENDELLIPSIS,
                                                    20, 42, 420, 20, hDlg, nullptr, GetModuleHandleW(nullptr), nullptr);
                    data->lblDir = CreateWindowExW(0, L"STATIC", data->folderPath.c_str(), WS_CHILD | WS_VISIBLE | SS_ENDELLIPSIS,
                                                   20, 64, 420, 20, hDlg, nullptr, GetModuleHandleW(nullptr), nullptr);

                    HWND btnView = CreateWindowExW(0, L"BUTTON", L"VIEW IMAGE", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                                   105, 96, 105, 32, hDlg, (HMENU)7001, GetModuleHandleW(nullptr), nullptr);
                    HWND btnFolder = CreateWindowExW(0, L"BUTTON", L"OPEN FOLDER", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                                     220, 96, 105, 32, hDlg, (HMENU)7002, GetModuleHandleW(nullptr), nullptr);
                    HWND btnClose = CreateWindowExW(0, L"BUTTON", L"CLOSE", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                                    335, 96, 105, 32, hDlg, (HMENU)7003, GetModuleHandleW(nullptr), nullptr);

                    SendMessageW(data->lblTitle, WM_SETFONT, (WPARAM)data->hTitleFont, TRUE);
                    SendMessageW(data->lblFile, WM_SETFONT, (WPARAM)data->hBodyFont, TRUE);
                    SendMessageW(data->lblDir, WM_SETFONT, (WPARAM)data->hBodyFont, TRUE);
                    SendMessageW(btnView, WM_SETFONT, (WPARAM)data->hBodyFont, TRUE);
                    SendMessageW(btnFolder, WM_SETFONT, (WPARAM)data->hBodyFont, TRUE);
                    SendMessageW(btnClose, WM_SETFONT, (WPARAM)data->hBodyFont, TRUE);

                    SetTimer(hDlg, 8888, 4000, nullptr);
                    return 0;
                }
                case WM_DRAWITEM:
                    if (data) {
                        drawCyberButton(reinterpret_cast<LPDRAWITEMSTRUCT>(lp), data->hBodyFont);
                        return TRUE;
                    }
                    break;
                case WM_TIMER:
                    if (wp == 8888) {
                        KillTimer(hDlg, 8888);
                        DestroyWindow(hDlg);
                        return 0;
                    }
                    break;
                case WM_CTLCOLORSTATIC: {
                    if (!data) break;
                    HDC hdc = (HDC)wp;
                    HWND hCtrl = (HWND)lp;
                    if (hCtrl == data->lblTitle) SetTextColor(hdc, Theme::NeonPink);
                    else if (hCtrl == data->lblFile) SetTextColor(hdc, Theme::TextPrimary);
                    else SetTextColor(hdc, Theme::TextSecondary);
                    SetBkColor(hdc, Theme::BgDark);
                    return (LRESULT)data->hBg;
                }
                case WM_COMMAND: {
                    int id = LOWORD(wp);
                    if (id == 7001) {
                        if (data) ShellExecuteW(nullptr, L"open", data->fullPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                        DestroyWindow(hDlg);
                        return 0;
                    } else if (id == 7002) {
                        if (data) ShellExecuteW(nullptr, L"open", data->folderPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                        DestroyWindow(hDlg);
                        return 0;
                    } else if (id == 7003 || id == IDCANCEL) {
                        DestroyWindow(hDlg);
                        return 0;
                    }
                    break;
                }
                case WM_NCDESTROY:
                    if (data) {
                        if (data->hBg) DeleteObject(data->hBg);
                        if (data->hTitleFont) DeleteObject(data->hTitleFont);
                        if (data->hBodyFont) DeleteObject(data->hBodyFont);
                        delete data;
                        SetWindowLongPtrW(hDlg, GWLP_USERDATA, 0);
                    }
                    return 0;
            }
            return DefWindowProcW(hDlg, msg, wp, lp);
        };
        wc.lpszClassName = L"Hyler_ScreenshotPrompt";
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.hbrBackground = CreateSolidBrush(Theme::BgDark);
        RegisterClassW(&wc);
        s_classRegistered = true;
    }

    RECT rcMain;
    GetWindowRect(m_hWnd, &rcMain);
    int dw = 475, dh = 175;
    int dx = rcMain.left + (rcMain.right - rcMain.left - dw) / 2;
    int dy = rcMain.top + (rcMain.bottom - rcMain.top - dh) / 2;

    HWND hDlg = CreateWindowExW(
        WS_EX_TOPMOST, L"Hyler_ScreenshotPrompt", L"Screenshot Saved // Hyler",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        dx, dy, dw, dh, m_hWnd, nullptr, GetModuleHandleW(nullptr), pData
    );
    if (hDlg) {
        applyModalThemeChrome(hDlg);
        m_hScreenshotPrompt = hDlg;
    }
}

void MainWindow::openQualityDialog() {
    struct QualityOption {
        std::string preset;
        std::wstring label;
    };
    static const QualityOption options[] = {
        { "4k",     L"4K (2160p Ultra HD)" },
        { "1440p",  L"1440p (2K Quad HD)" },
        { "1080p",  L"1080p (Full HD)" },
        { "720p",   L"720p (HD)" },
        { "480p",   L"480p (SD)" },
        { "360p",   L"360p (Low)" },
        { "lowest", L"Lowest (144p Data Saver)" },
        { "auto",   L"Auto (Best Available)" }
    };

    struct QData {
        std::string chosen;
        std::string current;
    } qData;
    qData.current = m_controller->getVideoQuality();

    static bool s_qReg = false;
    if (!s_qReg) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = [](HWND hDlg, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
            static QData* data = nullptr;
            static HBRUSH hBg = nullptr;
            static HFONT hFont = nullptr;

            if (msg == WM_CREATE) {
                auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
                data = static_cast<QData*>(cs->lpCreateParams);
                hBg = CreateSolidBrush(Theme::BgDark);
                hFont = CreateFontW(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::uiFontName());

                HWND lbl = CreateWindowExW(0, L"STATIC", L"SELECT YOUTUBE / STREAM QUALITY:", WS_CHILD | WS_VISIBLE,
                                           20, 14, 320, 20, hDlg, nullptr, GetModuleHandleW(nullptr), nullptr);
                SendMessageW(lbl, WM_SETFONT, (WPARAM)hFont, TRUE);

                int startY = 40;
                for (int i = 0; i < 8; ++i) {
                    std::wstring title = options[i].label;
                    if (data && options[i].preset == data->current) title += L"  [ACTIVE]";
                    HWND btn = CreateWindowExW(0, L"BUTTON", title.c_str(),
                                               WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                               20, startY + i * 36, 320, 30,
                                               hDlg, (HMENU)(INT_PTR)(8000 + i), GetModuleHandleW(nullptr), nullptr);
                    SendMessageW(btn, WM_SETFONT, (WPARAM)hFont, TRUE);
                }
                return 0;
            } else if (msg == WM_CTLCOLORSTATIC) {
                HDC hdc = (HDC)wp;
                SetTextColor(hdc, Theme::NeonPink);
                SetBkColor(hdc, Theme::BgDark);
                return (LRESULT)hBg;
            } else if (msg == WM_DRAWITEM) {
                auto* dis = reinterpret_cast<LPDRAWITEMSTRUCT>(lp);
                int id = dis->CtlID;
                bool isActive = (id >= 8000 && id < 8008 && data && options[id - 8000].preset == data->current);
                drawCyberButton(dis, hFont, isActive);
                return TRUE;
            } else if (msg == WM_COMMAND) {
                int id = LOWORD(wp);
                if (id >= 8000 && id < 8008) {
                    if (data) data->chosen = options[id - 8000].preset;
                    DestroyWindow(hDlg);
                    return 0;
                }
            } else if (msg == WM_KEYDOWN && wp == VK_ESCAPE) {
                DestroyWindow(hDlg);
                return 0;
            } else if (msg == WM_DESTROY) {
                if (hBg) DeleteObject(hBg);
                if (hFont) DeleteObject(hFont);
                HWND hParent = GetParent(hDlg);
                if (hParent) PostMessageW(hParent, WM_NULL, 0, 0);
                return 0;
            }
            return DefWindowProcW(hDlg, msg, wp, lp);
        };
        wc.lpszClassName = L"Hyler_QualityDialog";
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.hbrBackground = CreateSolidBrush(Theme::BgDark);
        RegisterClassW(&wc);
        s_qReg = true;
    }

    RECT rcMain;
    GetWindowRect(m_hWnd, &rcMain);
    int dw = 370, dh = 380;
    int dx = rcMain.left + (rcMain.right - rcMain.left - dw) / 2;
    int dy = rcMain.top + (rcMain.bottom - rcMain.top - dh) / 2;

    HWND hDlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME, L"Hyler_QualityDialog", L"Stream Quality // Hyler",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        dx, dy, dw, dh, m_hWnd, nullptr, GetModuleHandleW(nullptr), &qData
    );
    m_hActiveModal = hDlg;
    applyModalThemeChrome(hDlg);
    EnableWindow(m_hWnd, FALSE);

    MSG msg = {};
    while (IsWindow(hDlg) && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    m_hActiveModal = nullptr;
    EnableWindow(m_hWnd, TRUE);
    SetForegroundWindow(m_hWnd);
    if (msg.message == WM_QUIT) PostQuitMessage((int)msg.wParam);

    if (!qData.chosen.empty()) {
        m_controller->setVideoQuality(qData.chosen);
        m_controlBar->setQualityLabel(qData.chosen);
        SettingsManager::instance().setVideoQuality(qData.chosen);
    }
}

void MainWindow::openScreenshotSelector(bool restoreTrashMode) {
    auto& source = restoreTrashMode ? m_sessionTrash : m_sessionScreenshots;
    if (source.empty()) {
        if (m_osdOverlay) {
            m_osdOverlay->showToast(
                restoreTrashMode ? L"TRASH EMPTY" : L"NO SCREENSHOTS",
                restoreTrashMode ? L"No deleted screenshots to restore" : L"Capture screenshots with S first",
                Theme::TextSecondary
            );
        }
        return;
    }

    struct SelData {
        std::vector<ScreenshotRecord> items;
        int selectedIdx{0};
        bool confirmed{false};
        bool restoreMode{false};
    } selData;
    selData.items = source;
    selData.selectedIdx = static_cast<int>(source.size()) - 1;
    selData.restoreMode = restoreTrashMode;

    static bool s_selReg = false;
    if (!s_selReg) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = [](HWND hDlg, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
            static SelData* pData = nullptr;
            static HFONT hFont = nullptr;
            static HFONT hTitleFont = nullptr;

            if (msg == WM_CREATE) {
                auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
                pData = static_cast<SelData*>(cs->lpCreateParams);
                hFont = CreateFontW(-12, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::uiFontName());
                hTitleFont = CreateFontW(-14, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                         DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                         CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::brandFontName());
                return 0;
            } else if (msg == WM_PAINT) {
                PAINTSTRUCT ps;
                HDC hdc = BeginPaint(hDlg, &ps);
                RECT rc;
                GetClientRect(hDlg, &rc);
                HBRUSH hBg = CreateSolidBrush(Theme::BgDark);
                FillRect(hdc, &rc, hBg);
                DeleteObject(hBg);

                COLORREF acc = (pData && pData->restoreMode) ? Theme::StatusSuccess : Theme::StatusDanger;
                HPEN hBorder = CreatePen(PS_SOLID, 2, acc);
                HGDIOBJ oP = SelectObject(hdc, hBorder);
                HGDIOBJ oB = SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, 0, 0, rc.right, rc.bottom);
                SelectObject(hdc, oP);
                SelectObject(hdc, oB);
                DeleteObject(hBorder);

                if (pData && !pData->items.empty()) {
                    SetBkMode(hdc, TRANSPARENT);
                    SelectObject(hdc, hTitleFont);
                    SetTextColor(hdc, acc);
                    RECT rcHdr = { 20, 14, rc.right - 20, 40 };
                    std::wstring hdr = pData->restoreMode
                        ? L"RESTORE DELETED SCREENSHOT  (← / → NAVIGATE  •  ENTER / Z RESTORE  •  ESC CLOSE)"
                        : L"DELETE SPECIFIC SCREENSHOT  (← / → NAVIGATE  •  ENTER / D DELETE  •  ESC CLOSE)";
                    DrawTextW(hdc, hdr.c_str(), -1, &rcHdr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

                    int cardW = 190;
                    int cardH = 110;
                    int gap = 14;
                    int visibleCount = std::min<int>(3, static_cast<int>(pData->items.size()));
                    int startIdx = std::max(0, std::min(pData->selectedIdx - 1, static_cast<int>(pData->items.size()) - visibleCount));
                    int totalW = visibleCount * cardW + (visibleCount - 1) * gap;
                    int startX = (rc.right - totalW) / 2;

                    for (int i = 0; i < visibleCount; ++i) {
                        int idx = startIdx + i;
                        int cx = startX + i * (cardW + gap);
                        RECT rcCard = { cx, 56, cx + cardW, 56 + cardH };
                        bool isSel = (idx == pData->selectedIdx);
                        HBRUSH hC = CreateSolidBrush(isSel ? Theme::ButtonBgActive : Theme::PanelBg);
                        HPEN hP = CreatePen(PS_SOLID, isSel ? 2 : 1, isSel ? acc : Theme::BorderSubtle);
                        SelectObject(hdc, hC);
                        SelectObject(hdc, hP);
                        RoundRect(hdc, rcCard.left, rcCard.top, rcCard.right, rcCard.bottom, 10, 10);
                        DeleteObject(hP);
                        DeleteObject(hC);

                        SelectObject(hdc, hTitleFont);
                        SetTextColor(hdc, isSel ? acc : Theme::TextSecondary);
                        RECT rcNum = { rcCard.left + 10, rcCard.top + 12, rcCard.right - 10, rcCard.top + 36 };
                        std::wstring badge = L"#" + std::to_wstring(idx + 1) + (isSel ? L"  [SELECTED]" : L"");
                        DrawTextW(hdc, badge.c_str(), -1, &rcNum, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

                        SelectObject(hdc, hFont);
                        SetTextColor(hdc, Theme::TextPrimary);
                        RECT rcName = { rcCard.left + 10, rcCard.top + 42, rcCard.right - 10, rcCard.bottom - 12 };
                        DrawTextW(hdc, pData->items[idx].filename.c_str(), -1, &rcName, DT_CENTER | DT_VCENTER | DT_WORDBREAK);
                    }
                }
                EndPaint(hDlg, &ps);
                return 0;
            } else if (msg == WM_KEYDOWN) {
                if (wp == VK_ESCAPE) {
                    DestroyWindow(hDlg);
                    return 0;
                } else if (wp == VK_LEFT && pData && pData->selectedIdx > 0) {
                    pData->selectedIdx--;
                    InvalidateRect(hDlg, nullptr, FALSE);
                    return 0;
                } else if (wp == VK_RIGHT && pData && pData->selectedIdx + 1 < static_cast<int>(pData->items.size())) {
                    pData->selectedIdx++;
                    InvalidateRect(hDlg, nullptr, FALSE);
                    return 0;
                } else if (wp == VK_RETURN || (pData && ((!pData->restoreMode && wp == 'D') || (pData->restoreMode && wp == 'Z')))) {
                    if (pData) pData->confirmed = true;
                    DestroyWindow(hDlg);
                    return 0;
                }
            } else if (msg == WM_DESTROY) {
                if (hFont) DeleteObject(hFont);
                if (hTitleFont) DeleteObject(hTitleFont);
                HWND hParent = GetParent(hDlg);
                if (hParent) PostMessageW(hParent, WM_NULL, 0, 0);
                return 0;
            }
            return DefWindowProcW(hDlg, msg, wp, lp);
        };
        wc.lpszClassName = L"Hyler_ScreenshotSelector";
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        RegisterClassW(&wc);
        s_selReg = true;
    }

    RECT rcMain;
    GetWindowRect(m_hWnd, &rcMain);
    int dw = 640, dh = 200;
    int dx = rcMain.left + (rcMain.right - rcMain.left - dw) / 2;
    int dy = rcMain.top + (rcMain.bottom - rcMain.top - dh) / 2;

    HWND hDlg = CreateWindowExW(
        WS_EX_TOPMOST, L"Hyler_ScreenshotSelector",
        restoreTrashMode ? L"Restore Screenshot" : L"Delete Screenshot",
        WS_POPUP | WS_VISIBLE,
        dx, dy, dw, dh, m_hWnd, nullptr, GetModuleHandleW(nullptr), &selData
    );
    m_hActiveModal = hDlg;
    EnableWindow(m_hWnd, FALSE);
    SetFocus(hDlg);

    MSG msg = {};
    while (IsWindow(hDlg) && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    m_hActiveModal = nullptr;
    EnableWindow(m_hWnd, TRUE);
    SetForegroundWindow(m_hWnd);
    if (msg.message == WM_QUIT) PostQuitMessage((int)msg.wParam);

    if (selData.confirmed && selData.selectedIdx >= 0 && selData.selectedIdx < static_cast<int>(source.size())) {
        ScreenshotRecord rec = source[selData.selectedIdx];
        source.erase(source.begin() + selData.selectedIdx);
        std::error_code ec;
        if (restoreTrashMode) {
            fs::rename(rec.trashPath, rec.originalPath, ec);
            if (ec) {
                fs::copy_file(rec.trashPath, rec.originalPath, fs::copy_options::overwrite_existing, ec);
                fs::remove(rec.trashPath, ec);
            }
            rec.trashPath.clear();
            m_sessionScreenshots.push_back(rec);
            if (m_osdOverlay) m_osdOverlay->showToast(L"RESTORED CAPTURE", rec.filename, Theme::StatusSuccess);
        } else {
            fs::path trashDir = fs::temp_directory_path() / L"Hyler_Trash";
            fs::create_directories(trashDir, ec);
            fs::path trashPath = trashDir / rec.filename;
            fs::rename(rec.originalPath, trashPath, ec);
            if (ec) {
                fs::copy_file(rec.originalPath, trashPath, fs::copy_options::overwrite_existing, ec);
                fs::remove(rec.originalPath, ec);
            }
            rec.trashPath = trashPath.wstring();
            m_sessionTrash.push_back(rec);
            if (m_osdOverlay) m_osdOverlay->showToast(L"DELETED CAPTURE", rec.filename + L"  (Ctrl+Z to Restore)", Theme::StatusDanger);
        }
    }
}

void MainWindow::openSubtitleConfigDialog() {
    struct SubDlgData {
        MpvController* ctrl;
        int fontSize;
        int colorIdx;
        int bgOpacity;
    } subData;
    subData.ctrl = m_controller.get();
    subData.fontSize = SettingsManager::instance().getSubFontSize();
    std::string curCol = SettingsManager::instance().getSubColor();
    subData.colorIdx = (curCol == "#FFE600") ? 1 : (curCol == "#00E5FF" ? 2 : (curCol == "#FF2A85" ? 3 : 0));
    subData.bgOpacity = SettingsManager::instance().getSubBgOpacity();

    static const char* kColorHexes[] = { "#FFFFFF", "#FFE600", "#00E5FF", "#FF2A85" };
    static const wchar_t* kColorNames[] = { L"White", L"Cinema Yellow", L"Cyber Cyan", L"Neon Pink" };

    static bool s_subReg = false;
    if (!s_subReg) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = [](HWND hDlg, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
            static SubDlgData* pData = nullptr;
            static HFONT hFont = nullptr;
            static HBRUSH hBg = nullptr;
            static HBRUSH hPanel = nullptr;

            auto refreshLabels = [&]() {
                if (!pData || !pData->ctrl) return;
                SetDlgItemTextW(hDlg, 8601, (L"TRACK: " + toWideString(pData->ctrl->getSubtitleTrackInfo())).c_str());
                std::wostringstream ss;
                ss << L"SYNC DELAY: " << std::fixed << std::setprecision(1) << pData->ctrl->getSubDelay() << L" s";
                SetDlgItemTextW(hDlg, 8602, ss.str().c_str());
                SetDlgItemTextW(hDlg, 8603, (L"FONT SIZE: " + std::to_wstring(pData->fontSize) + L" px").c_str());
                SetDlgItemTextW(hDlg, 8604, (L"TEXT COLOR: " + std::wstring(kColorNames[pData->colorIdx])).c_str());
                SetDlgItemTextW(hDlg, 8605, (L"BG OPACITY: " + std::to_wstring(pData->bgOpacity) + L"%").c_str());
            };

            if (msg == WM_CREATE) {
                auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
                pData = static_cast<SubDlgData*>(cs->lpCreateParams);
                hBg = CreateSolidBrush(Theme::BgDark);
                hPanel = CreateSolidBrush(Theme::PanelBg);
                hFont = CreateFontW(-12, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::uiFontName());

                auto addLbl = [&](int id, int y) {
                    HWND h = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE, 20, y, 240, 24, hDlg, (HMENU)(INT_PTR)id, GetModuleHandleW(nullptr), nullptr);
                    SendMessageW(h, WM_SETFONT, (WPARAM)hFont, TRUE);
                };
                auto addBtn = [&](int id, const wchar_t* t, int x, int y, int w) {
                    HWND h = CreateWindowExW(0, L"BUTTON", t, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, x, y, w, 28, hDlg, (HMENU)(INT_PTR)id, GetModuleHandleW(nullptr), nullptr);
                    SendMessageW(h, WM_SETFONT, (WPARAM)hFont, TRUE);
                };

                addLbl(8601, 20);
                addBtn(8610, L"CYCLE TRACK", 270, 16, 130);

                addLbl(8602, 62);
                addBtn(8611, L"-0.1s", 270, 58, 42);
                addBtn(8612, L"+0.1s", 316, 58, 42);
                addBtn(8613, L"0.0s", 362, 58, 38);

                addLbl(8603, 104);
                addBtn(8614, L"-", 270, 100, 62);
                addBtn(8615, L"+", 338, 100, 62);

                addLbl(8604, 146);
                addBtn(8616, L"CYCLE COLOR", 270, 142, 130);

                addLbl(8605, 188);
                addBtn(8617, L"-20%", 270, 184, 62);
                addBtn(8618, L"+20%", 338, 184, 62);

                addBtn(8619, L"CLOSE", 150, 232, 120);
                refreshLabels();
                return 0;
            } else if (msg == WM_CTLCOLORSTATIC) {
                HDC hdc = (HDC)wp;
                SetTextColor(hdc, Theme::TextPrimary);
                SetBkColor(hdc, Theme::BgDark);
                return (LRESULT)hBg;
            } else if (msg == WM_DRAWITEM) {
                drawCyberButton(reinterpret_cast<LPDRAWITEMSTRUCT>(lp), hFont);
                return TRUE;
            } else if (msg == WM_COMMAND && pData && pData->ctrl) {
                int id = LOWORD(wp);
                if (id == 8610) { pData->ctrl->cycleSubtitles(); Sleep(40); refreshLabels(); return 0; }
                if (id == 8611) { pData->ctrl->adjustSubDelay(-0.1); refreshLabels(); return 0; }
                if (id == 8612) { pData->ctrl->adjustSubDelay(0.1); refreshLabels(); return 0; }
                if (id == 8613) { pData->ctrl->resetSubDelay(); refreshLabels(); return 0; }
                if (id == 8614) { pData->fontSize = std::max(20, pData->fontSize - 4); }
                if (id == 8615) { pData->fontSize = std::min(80, pData->fontSize + 4); }
                if (id == 8616) { pData->colorIdx = (pData->colorIdx + 1) % 4; }
                if (id == 8617) { pData->bgOpacity = std::max(0, pData->bgOpacity - 20); }
                if (id == 8618) { pData->bgOpacity = std::min(100, pData->bgOpacity + 20); }
                if (id == 8619) { DestroyWindow(hDlg); return 0; }

                SettingsManager::instance().setSubFontSize(pData->fontSize);
                SettingsManager::instance().setSubColor(kColorHexes[pData->colorIdx]);
                SettingsManager::instance().setSubBgOpacity(pData->bgOpacity);
                pData->ctrl->setSubStyle(pData->fontSize, kColorHexes[pData->colorIdx], pData->bgOpacity);
                refreshLabels();
                return 0;
            } else if (msg == WM_KEYDOWN && wp == VK_ESCAPE) {
                DestroyWindow(hDlg);
                return 0;
            } else if (msg == WM_DESTROY) {
                if (hBg) DeleteObject(hBg);
                if (hPanel) DeleteObject(hPanel);
                if (hFont) DeleteObject(hFont);
                HWND hParent = GetParent(hDlg);
                if (hParent) PostMessageW(hParent, WM_NULL, 0, 0);
                return 0;
            }
            return DefWindowProcW(hDlg, msg, wp, lp);
        };
        wc.lpszClassName = L"Hyler_SubtitleConfig";
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.hbrBackground = CreateSolidBrush(Theme::BgDark);
        RegisterClassW(&wc);
        s_subReg = true;
    }

    RECT rcMain;
    GetWindowRect(m_hWnd, &rcMain);
    int dw = 435, dh = 315;
    int dx = rcMain.left + (rcMain.right - rcMain.left - dw) / 2;
    int dy = rcMain.top + (rcMain.bottom - rcMain.top - dh) / 2;

    HWND hDlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME, L"Hyler_SubtitleConfig", L"Subtitles & Sync // Hyler",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        dx, dy, dw, dh, m_hWnd, nullptr, GetModuleHandleW(nullptr), &subData
    );
    m_hActiveModal = hDlg;
    applyModalThemeChrome(hDlg);
    EnableWindow(m_hWnd, FALSE);

    MSG msg = {};
    while (IsWindow(hDlg) && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    m_hActiveModal = nullptr;
    EnableWindow(m_hWnd, TRUE);
    SetForegroundWindow(m_hWnd);
    if (msg.message == WM_QUIT) PostQuitMessage((int)msg.wParam);
}

void MainWindow::openSettingsDialog() {
    struct SetDlgData {
        MainWindow* win;
        int seekStep;
        int themeId;
        int accentId;
        int motionId;
        bool brandFont;
    } sData;
    auto& sm = SettingsManager::instance();
    sData.win = this;
    sData.seekStep = m_seekStepSeconds;
    sData.themeId = sm.getThemeId();
    sData.accentId = sm.getAccentId();
    sData.motionId = sm.getMotionProfile();
    sData.brandFont = sm.getBrandTypography();

    static const wchar_t* kThemeNames[] = { L"Obsidian Dark", L"OLED Black", L"High-Contrast Light" };
    static const wchar_t* kAccentNames[] = { L"Neon Pink", L"Cyber Cyan", L"Electric Violet", L"Emerald", L"Amber" };
    static const wchar_t* kMotionNames[] = { L"Balanced", L"Showcase", L"Reduced Motion" };

    static bool s_setReg = false;
    if (!s_setReg) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = [](HWND hDlg, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
            static SetDlgData* pData = nullptr;
            static HFONT hFont = nullptr;
            static HBRUSH hBg = nullptr;

            auto refreshUi = [&]() {
                if (!pData) return;
                SetDlgItemTextW(hDlg, 8701, (L"SEEK STEP: " + std::to_wstring(pData->seekStep) + L"s").c_str());
                SetDlgItemTextW(hDlg, 8703, (L"THEME: " + std::wstring(kThemeNames[pData->themeId % 3])).c_str());
                SetDlgItemTextW(hDlg, 8704, (L"ACCENT: " + std::wstring(kAccentNames[pData->accentId % 5])).c_str());
                SetDlgItemTextW(hDlg, 8705, (L"MOTION: " + std::wstring(kMotionNames[pData->motionId % 3])).c_str());
                SetDlgItemTextW(hDlg, 8706, pData->brandFont ? L"TYPOGRAPHY: BRAND (BAHNSCHRIFT)" : L"TYPOGRAPHY: SYSTEM (SEGOE UI)");
            };

            if (msg == WM_CREATE) {
                auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
                pData = static_cast<SetDlgData*>(cs->lpCreateParams);
                hBg = CreateSolidBrush(Theme::BgDark);
                hFont = CreateFontW(-12, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::uiFontName());

                auto addBtn = [&](int id, int y) {
                    HWND h = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                             24, y, 360, 32, hDlg, (HMENU)(INT_PTR)id, GetModuleHandleW(nullptr), nullptr);
                    SendMessageW(h, WM_SETFONT, (WPARAM)hFont, TRUE);
                };
                addBtn(8701, 20);
                addBtn(8703, 60);
                addBtn(8704, 100);
                addBtn(8705, 140);
                addBtn(8706, 180);

                HWND btnClose = CreateWindowExW(0, L"BUTTON", L"DONE", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                                144, 232, 120, 32, hDlg, (HMENU)8707, GetModuleHandleW(nullptr), nullptr);
                SendMessageW(btnClose, WM_SETFONT, (WPARAM)hFont, TRUE);
                refreshUi();
                return 0;
            } else if (msg == WM_ERASEBKGND) {
                return 1;
            } else if (msg == WM_PAINT) {
                PAINTSTRUCT ps;
                HDC hdc = BeginPaint(hDlg, &ps);
                RECT rc;
                GetClientRect(hDlg, &rc);
                FillRect(hdc, &rc, hBg);
                EndPaint(hDlg, &ps);
                return 0;
            } else if (msg == WM_DRAWITEM) {
                drawCyberButton(reinterpret_cast<LPDRAWITEMSTRUCT>(lp), hFont);
                return TRUE;
            } else if (msg == WM_COMMAND && pData) {
                int id = LOWORD(wp);
                auto& s = SettingsManager::instance();
                if (id == 8701) {
                    pData->seekStep = (pData->seekStep == 1) ? 5 : (pData->seekStep == 5 ? 10 : 1);
                    pData->win->m_seekStepSeconds = pData->seekStep;
                    s.setSeekStepSeconds(pData->seekStep);
                } else if (id == 8703) {
                    pData->themeId = (pData->themeId + 1) % 3;
                    s.setThemeId(pData->themeId);
                } else if (id == 8704) {
                    pData->accentId = (pData->accentId + 1) % 5;
                    s.setAccentId(pData->accentId);
                } else if (id == 8705) {
                    pData->motionId = (pData->motionId + 1) % 3;
                    s.setMotionProfile(pData->motionId);
                } else if (id == 8706) {
                    pData->brandFont = !pData->brandFont;
                    s.setBrandTypography(pData->brandFont);
                } else if (id == 8707) {
                    DestroyWindow(hDlg);
                    return 0;
                }

                Theme::apply(
                    static_cast<Theme::ThemeId>(pData->themeId),
                    static_cast<Theme::AccentId>(pData->accentId),
                    static_cast<Theme::MotionProfile>(pData->motionId),
                    pData->brandFont
                );
                DeleteObject(hBg);
                hBg = CreateSolidBrush(Theme::BgDark);
                applyModalThemeChrome(hDlg);
                pData->win->applyThemeEverywhere();
                refreshUi();
                InvalidateRect(hDlg, nullptr, TRUE);
                return 0;
            } else if (msg == WM_KEYDOWN && wp == VK_ESCAPE) {
                DestroyWindow(hDlg);
                return 0;
            } else if (msg == WM_DESTROY) {
                if (hBg) DeleteObject(hBg);
                if (hFont) DeleteObject(hFont);
                HWND hParent = GetParent(hDlg);
                if (hParent) PostMessageW(hParent, WM_NULL, 0, 0);
                return 0;
            }
            return DefWindowProcW(hDlg, msg, wp, lp);
        };
        wc.lpszClassName = L"Hyler_SettingsDialog";
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        RegisterClassW(&wc);
        s_setReg = true;
    }

    RECT rcMain;
    GetWindowRect(m_hWnd, &rcMain);
    int dw = 425, dh = 315;
    int dx = rcMain.left + (rcMain.right - rcMain.left - dw) / 2;
    int dy = rcMain.top + (rcMain.bottom - rcMain.top - dh) / 2;

    HWND hDlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME, L"Hyler_SettingsDialog", L"Settings & Customization // Hyler",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        dx, dy, dw, dh, m_hWnd, nullptr, GetModuleHandleW(nullptr), &sData
    );
    m_hActiveModal = hDlg;
    applyModalThemeChrome(hDlg);
    EnableWindow(m_hWnd, FALSE);

    MSG msg = {};
    while (IsWindow(hDlg) && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    m_hActiveModal = nullptr;
    EnableWindow(m_hWnd, TRUE);
    SetForegroundWindow(m_hWnd);
    if (msg.message == WM_QUIT) PostQuitMessage((int)msg.wParam);
}

void MainWindow::openBackdropGalleryDialog() {
    struct BdData {
        MainWindow* win;
        int currentStyle;
    } bdData{ this, m_videoWidget ? m_videoWidget->getBackdropStyle() : 0 };

    static const wchar_t* kNames[] = {
        L"1. DITHER WAVES  —  Retro Bayer matrix animated wave field",
        L"2. PARTICLES  —  Ambient drifting network with mouse reaction",
        L"3. FAULTY TERMINAL  —  CRT scanlines & glitch simulation",
        L"4. GRID MOTION  —  Interactive gliding matrix lattice",
        L"5. MINIMALIST OLED  —  Pure pitch-black OLED standby"
    };

    static bool s_bdReg = false;
    if (!s_bdReg) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = [](HWND hDlg, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
            static BdData* pData = nullptr;
            static HFONT hFont = nullptr;
            static HBRUSH hBg = nullptr;

            if (msg == WM_CREATE) {
                auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
                pData = static_cast<BdData*>(cs->lpCreateParams);
                hBg = CreateSolidBrush(Theme::BgDark);
                hFont = CreateFontW(-12, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::uiFontName());

                HWND lbl = CreateWindowExW(0, L"STATIC", L"ACCORDION BACKDROP GALLERY (LIVE PREVIEW):", WS_CHILD | WS_VISIBLE,
                                           20, 14, 420, 20, hDlg, nullptr, GetModuleHandleW(nullptr), nullptr);
                SendMessageW(lbl, WM_SETFONT, (WPARAM)hFont, TRUE);

                for (int i = 0; i < 5; ++i) {
                    HWND btn = CreateWindowExW(0, L"BUTTON", kNames[i], WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                               20, 42 + i * 42, 420, 34, hDlg, (HMENU)(INT_PTR)(8800 + i), GetModuleHandleW(nullptr), nullptr);
                    SendMessageW(btn, WM_SETFONT, (WPARAM)hFont, TRUE);
                }

                HWND btnOk = CreateWindowExW(0, L"BUTTON", L"APPLY & CLOSE", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                             160, 260, 140, 32, hDlg, (HMENU)8810, GetModuleHandleW(nullptr), nullptr);
                SendMessageW(btnOk, WM_SETFONT, (WPARAM)hFont, TRUE);
                return 0;
            } else if (msg == WM_CTLCOLORSTATIC) {
                HDC hdc = (HDC)wp;
                SetTextColor(hdc, Theme::NeonPink);
                SetBkColor(hdc, Theme::BgDark);
                return (LRESULT)hBg;
            } else if (msg == WM_DRAWITEM) {
                auto* dis = reinterpret_cast<LPDRAWITEMSTRUCT>(lp);
                int id = dis->CtlID;
                bool active = (id >= 8800 && id < 8805 && pData && (id - 8800) == pData->currentStyle);
                drawCyberButton(dis, hFont, active);
                return TRUE;
            } else if (msg == WM_COMMAND && pData) {
                int id = LOWORD(wp);
                if (id >= 8800 && id < 8805) {
                    pData->currentStyle = id - 8800;
                    SettingsManager::instance().setBackdropStyle(pData->currentStyle);
                    if (pData->win->m_videoWidget) {
                        pData->win->m_videoWidget->setBackdropStyle(pData->currentStyle);
                    }
                    InvalidateRect(hDlg, nullptr, TRUE);
                    return 0;
                } else if (id == 8810) {
                    DestroyWindow(hDlg);
                    return 0;
                }
            } else if (msg == WM_KEYDOWN && wp == VK_ESCAPE) {
                DestroyWindow(hDlg);
                return 0;
            } else if (msg == WM_DESTROY) {
                if (hBg) DeleteObject(hBg);
                if (hFont) DeleteObject(hFont);
                HWND hParent = GetParent(hDlg);
                if (hParent) PostMessageW(hParent, WM_NULL, 0, 0);
                return 0;
            }
            return DefWindowProcW(hDlg, msg, wp, lp);
        };
        wc.lpszClassName = L"Hyler_BackdropGallery";
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.hbrBackground = CreateSolidBrush(Theme::BgDark);
        RegisterClassW(&wc);
        s_bdReg = true;
    }

    RECT rcMain;
    GetWindowRect(m_hWnd, &rcMain);
    int dw = 475, dh = 345;
    int dx = rcMain.left + (rcMain.right - rcMain.left - dw) / 2;
    int dy = rcMain.top + (rcMain.bottom - rcMain.top - dh) / 2;

    HWND hDlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME, L"Hyler_BackdropGallery", L"Backdrop Gallery // Hyler",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        dx, dy, dw, dh, m_hWnd, nullptr, GetModuleHandleW(nullptr), &bdData
    );
    m_hActiveModal = hDlg;
    applyModalThemeChrome(hDlg);
    EnableWindow(m_hWnd, FALSE);

    MSG msg = {};
    while (IsWindow(hDlg) && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    m_hActiveModal = nullptr;
    EnableWindow(m_hWnd, TRUE);
    SetForegroundWindow(m_hWnd);
    if (msg.message == WM_QUIT) PostQuitMessage((int)msg.wParam);
}

void MainWindow::createNewPlaylistDialog() {
    struct NewPlData {
        std::wstring name;
        bool confirmed{false};
    } data;

    static bool s_reg = false;
    if (!s_reg) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = [](HWND hDlg, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
            static NewPlData* pData = nullptr;
            static HFONT hFont = nullptr;
            static HBRUSH hBg = nullptr;
            static HBRUSH hEditBg = nullptr;

            if (msg == WM_CREATE) {
                auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
                pData = static_cast<NewPlData*>(cs->lpCreateParams);
                hBg = CreateSolidBrush(Theme::BgDark);
                hEditBg = CreateSolidBrush(Theme::PanelBg);
                hFont = CreateFontW(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::uiFontName());

                HWND lbl = CreateWindowExW(0, L"STATIC", L"NEW PLAYLIST NAME:", WS_CHILD | WS_VISIBLE,
                                           20, 16, 360, 20, hDlg, nullptr, GetModuleHandleW(nullptr), nullptr);
                HWND edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                            20, 42, 360, 28, hDlg, (HMENU)8901, GetModuleHandleW(nullptr), nullptr);
                HWND btnOk = CreateWindowExW(0, L"BUTTON", L"CREATE", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                             170, 84, 100, 32, hDlg, (HMENU)8902, GetModuleHandleW(nullptr), nullptr);
                HWND btnCancel = CreateWindowExW(0, L"BUTTON", L"CANCEL", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                                 280, 84, 100, 32, hDlg, (HMENU)8903, GetModuleHandleW(nullptr), nullptr);
                SendMessageW(lbl, WM_SETFONT, (WPARAM)hFont, TRUE);
                SendMessageW(edit, WM_SETFONT, (WPARAM)hFont, TRUE);
                SendMessageW(btnOk, WM_SETFONT, (WPARAM)hFont, TRUE);
                SendMessageW(btnCancel, WM_SETFONT, (WPARAM)hFont, TRUE);
                SetFocus(edit);
                return 0;
            } else if (msg == WM_CTLCOLORSTATIC) {
                SetTextColor((HDC)wp, Theme::NeonPink);
                SetBkColor((HDC)wp, Theme::BgDark);
                return (LRESULT)hBg;
            } else if (msg == WM_CTLCOLOREDIT) {
                SetTextColor((HDC)wp, Theme::TextPrimary);
                SetBkColor((HDC)wp, Theme::PanelBg);
                return (LRESULT)hEditBg;
            } else if (msg == WM_DRAWITEM) {
                drawCyberButton(reinterpret_cast<LPDRAWITEMSTRUCT>(lp), hFont);
                return TRUE;
            } else if (msg == WM_COMMAND) {
                int id = LOWORD(wp);
                if (id == 8902) {
                    wchar_t buf[256] = {};
                    GetDlgItemTextW(hDlg, 8901, buf, 256);
                    if (pData) {
                        pData->name = buf;
                        pData->confirmed = true;
                    }
                    DestroyWindow(hDlg);
                    return 0;
                } else if (id == 8903) {
                    DestroyWindow(hDlg);
                    return 0;
                }
            } else if (msg == WM_KEYDOWN && wp == VK_ESCAPE) {
                DestroyWindow(hDlg);
                return 0;
            } else if (msg == WM_DESTROY) {
                if (hBg) DeleteObject(hBg);
                if (hEditBg) DeleteObject(hEditBg);
                if (hFont) DeleteObject(hFont);
                HWND hParent = GetParent(hDlg);
                if (hParent) PostMessageW(hParent, WM_NULL, 0, 0);
                return 0;
            }
            return DefWindowProcW(hDlg, msg, wp, lp);
        };
        wc.lpszClassName = L"Hyler_NewPlaylistDialog";
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.hbrBackground = CreateSolidBrush(Theme::BgDark);
        RegisterClassW(&wc);
        s_reg = true;
    }

    RECT rcMain;
    GetWindowRect(m_hWnd, &rcMain);
    int dw = 415, dh = 170;
    int dx = rcMain.left + (rcMain.right - rcMain.left - dw) / 2;
    int dy = rcMain.top + (rcMain.bottom - rcMain.top - dh) / 2;

    HWND hDlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME, L"Hyler_NewPlaylistDialog", L"New Playlist // Hyler",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        dx, dy, dw, dh, m_hWnd, nullptr, GetModuleHandleW(nullptr), &data
    );
    m_hActiveModal = hDlg;
    applyModalThemeChrome(hDlg);
    EnableWindow(m_hWnd, FALSE);

    MSG msg = {};
    while (IsWindow(hDlg) && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    m_hActiveModal = nullptr;
    EnableWindow(m_hWnd, TRUE);
    SetForegroundWindow(m_hWnd);
    if (msg.message == WM_QUIT) PostQuitMessage((int)msg.wParam);

    if (data.confirmed && !data.name.empty()) {
        std::string plName = toUtf8String(data.name);
        m_activePlaylistName = plName;
        SettingsManager::instance().setActivePlaylistName(plName);
        m_playlist.clear();
        saveActivePlaylist();
        if (m_playlistSidebar) {
            m_playlistSidebar->setPlaylistNames(SettingsManager::instance().listPlaylists(), m_activePlaylistName);
            m_playlistSidebar->syncFromModel(m_playlist);
        }
    }
}

void MainWindow::openImportYouTubePlaylistDialog() {
    struct YtDlgData {
        std::wstring url;
        std::wstring playlistName;
        bool confirmed{false};
    } data;
    data.playlistName = toWideString(m_activePlaylistName);

    static bool s_reg = false;
    if (!s_reg) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = [](HWND hDlg, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
            static YtDlgData* pData = nullptr;
            static HFONT hFont = nullptr;
            static HBRUSH hBg = nullptr;
            static HBRUSH hEditBg = nullptr;

            if (msg == WM_CREATE) {
                auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
                pData = static_cast<YtDlgData*>(cs->lpCreateParams);
                hBg = CreateSolidBrush(Theme::BgDark);
                hEditBg = CreateSolidBrush(Theme::PanelBg);
                hFont = CreateFontW(-13, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                                    DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                    CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, Theme::uiFontName());

                HWND lbl1 = CreateWindowExW(0, L"STATIC", L"YOUTUBE PLAYLIST URL:", WS_CHILD | WS_VISIBLE,
                                            20, 16, 460, 20, hDlg, nullptr, GetModuleHandleW(nullptr), nullptr);
                HWND editUrl = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                               20, 40, 460, 28, hDlg, (HMENU)8951, GetModuleHandleW(nullptr), nullptr);

                HWND lbl2 = CreateWindowExW(0, L"STATIC", L"SAVE INTO PLAYLIST NAME:", WS_CHILD | WS_VISIBLE,
                                            20, 80, 460, 20, hDlg, nullptr, GetModuleHandleW(nullptr), nullptr);
                HWND editName = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", pData ? pData->playlistName.c_str() : L"Default",
                                                WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                                20, 104, 460, 28, hDlg, (HMENU)8952, GetModuleHandleW(nullptr), nullptr);

                HWND btnOk = CreateWindowExW(0, L"BUTTON", L"IMPORT", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                             270, 148, 100, 32, hDlg, (HMENU)8953, GetModuleHandleW(nullptr), nullptr);
                HWND btnCancel = CreateWindowExW(0, L"BUTTON", L"CANCEL", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                                 380, 148, 100, 32, hDlg, (HMENU)8954, GetModuleHandleW(nullptr), nullptr);

                SendMessageW(lbl1, WM_SETFONT, (WPARAM)hFont, TRUE);
                SendMessageW(editUrl, WM_SETFONT, (WPARAM)hFont, TRUE);
                SendMessageW(lbl2, WM_SETFONT, (WPARAM)hFont, TRUE);
                SendMessageW(editName, WM_SETFONT, (WPARAM)hFont, TRUE);
                SendMessageW(btnOk, WM_SETFONT, (WPARAM)hFont, TRUE);
                SendMessageW(btnCancel, WM_SETFONT, (WPARAM)hFont, TRUE);
                SetFocus(editUrl);
                return 0;
            } else if (msg == WM_CTLCOLORSTATIC) {
                SetTextColor((HDC)wp, Theme::NeonPink);
                SetBkColor((HDC)wp, Theme::BgDark);
                return (LRESULT)hBg;
            } else if (msg == WM_CTLCOLOREDIT) {
                SetTextColor((HDC)wp, Theme::TextPrimary);
                SetBkColor((HDC)wp, Theme::PanelBg);
                return (LRESULT)hEditBg;
            } else if (msg == WM_DRAWITEM) {
                drawCyberButton(reinterpret_cast<LPDRAWITEMSTRUCT>(lp), hFont);
                return TRUE;
            } else if (msg == WM_COMMAND) {
                int id = LOWORD(wp);
                if (id == 8953) {
                    wchar_t bufU[2048] = {};
                    wchar_t bufN[256] = {};
                    GetDlgItemTextW(hDlg, 8951, bufU, 2048);
                    GetDlgItemTextW(hDlg, 8952, bufN, 256);
                    if (pData) {
                        pData->url = bufU;
                        pData->playlistName = bufN;
                        pData->confirmed = true;
                    }
                    DestroyWindow(hDlg);
                    return 0;
                } else if (id == 8954) {
                    DestroyWindow(hDlg);
                    return 0;
                }
            } else if (msg == WM_KEYDOWN && wp == VK_ESCAPE) {
                DestroyWindow(hDlg);
                return 0;
            } else if (msg == WM_DESTROY) {
                if (hBg) DeleteObject(hBg);
                if (hEditBg) DeleteObject(hEditBg);
                if (hFont) DeleteObject(hFont);
                HWND hParent = GetParent(hDlg);
                if (hParent) PostMessageW(hParent, WM_NULL, 0, 0);
                return 0;
            }
            return DefWindowProcW(hDlg, msg, wp, lp);
        };
        wc.lpszClassName = L"Hyler_YtImportDialog";
        wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        wc.hbrBackground = CreateSolidBrush(Theme::BgDark);
        RegisterClassW(&wc);
        s_reg = true;
    }

    RECT rcMain;
    GetWindowRect(m_hWnd, &rcMain);
    int dw = 515, dh = 235;
    int dx = rcMain.left + (rcMain.right - rcMain.left - dw) / 2;
    int dy = rcMain.top + (rcMain.bottom - rcMain.top - dh) / 2;

    HWND hDlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME, L"Hyler_YtImportDialog", L"Import YouTube Playlist // Hyler",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        dx, dy, dw, dh, m_hWnd, nullptr, GetModuleHandleW(nullptr), &data
    );
    m_hActiveModal = hDlg;
    applyModalThemeChrome(hDlg);
    EnableWindow(m_hWnd, FALSE);

    MSG msg = {};
    while (IsWindow(hDlg) && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    m_hActiveModal = nullptr;
    EnableWindow(m_hWnd, TRUE);
    SetForegroundWindow(m_hWnd);
    if (msg.message == WM_QUIT) PostQuitMessage((int)msg.wParam);

    if (data.confirmed && !data.url.empty()) {
        std::string url = toUtf8String(data.url);
        std::string target = toUtf8String(data.playlistName);
        startYouTubePlaylistImport(url, target.empty() ? m_activePlaylistName : target);
    }
}
