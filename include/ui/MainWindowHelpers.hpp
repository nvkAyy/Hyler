#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include "ui/Theme.hpp"

namespace HylerUi {

inline std::wstring toWideString(const std::string& str) {
    if (str.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, nullptr, 0);
    if (len <= 0) return L"";
    std::wstring result(len - 1, 0);
    MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, &result[0], len);
    return result;
}

inline std::string toUtf8String(const std::wstring& wstr) {
    if (wstr.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return "";
    std::string result(len - 1, 0);
    WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), -1, &result[0], len, nullptr, nullptr);
    return result;
}

inline void drawCyberButton(LPDRAWITEMSTRUCT dis, HFONT hFont, bool isActive = false, COLORREF customAccent = 0) {
    if (!dis || dis->CtlType != ODT_BUTTON) return;
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    bool isPressed = (dis->itemState & ODS_SELECTED) || isActive;
    bool isFocused = (dis->itemState & ODS_FOCUS);

    COLORREF acc = (customAccent != 0) ? customAccent : Theme::NeonPink;
    COLORREF bgCol = isPressed ? Theme::ButtonBgActive : (isFocused ? Theme::ButtonBgHover : Theme::ButtonBg);
    COLORREF borderCol = isPressed ? Theme::NeonPinkHover : acc;
    COLORREF textCol = isPressed ? Theme::TextPrimary : acc;

    HBRUSH hBr = CreateSolidBrush(bgCol);
    HPEN hPen = CreatePen(PS_SOLID, isPressed ? 2 : 1, borderCol);
    HGDIOBJ oldBr = SelectObject(hdc, hBr);
    HGDIOBJ oldPen = SelectObject(hdc, hPen);

    RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, 10, 10);

    SelectObject(hdc, oldPen);
    SelectObject(hdc, oldBr);
    DeleteObject(hPen);
    DeleteObject(hBr);

    wchar_t text[128] = {};
    GetWindowTextW(dis->hwndItem, text, 128);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, textCol);
    if (hFont) SelectObject(hdc, hFont);
    DrawTextW(hdc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

} // namespace HylerUi
