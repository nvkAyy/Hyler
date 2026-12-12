#include "ui/Theme.hpp"

namespace Theme {

void apply(ThemeId theme, AccentId accent, MotionProfile motion, bool brandTypography) {
    g_themeId = theme;
    g_accentId = accent;
    g_motion = motion;
    g_brandTypography = brandTypography;

    COLORREF acc = RGB(255, 42, 133);
    COLORREF accHover = RGB(255, 80, 158);
    COLORREF accActiveBg = RGB(45, 12, 28);

    switch (accent) {
        case AccentId::CyberCyan:
            acc = RGB(0, 229, 255);
            accHover = RGB(90, 240, 255);
            accActiveBg = RGB(10, 42, 52);
            break;
        case AccentId::ElectricViolet:
            acc = RGB(168, 85, 247);
            accHover = RGB(192, 132, 252);
            accActiveBg = RGB(38, 18, 56);
            break;
        case AccentId::Emerald:
            acc = RGB(16, 185, 129);
            accHover = RGB(52, 211, 153);
            accActiveBg = RGB(10, 46, 34);
            break;
        case AccentId::Amber:
            acc = RGB(245, 158, 11);
            accHover = RGB(251, 191, 36);
            accActiveBg = RGB(52, 34, 8);
            break;
        case AccentId::NeonPink:
        default:
            break;
    }

    NeonPink = acc;
    NeonPinkHover = accHover;
    BorderNormal = acc;
    BorderActive = acc;
    TrackFill = acc;
    TextAccent = acc;

    if (theme == ThemeId::HighContrastLight) {
        BgDark         = RGB(244, 244, 248);
        PanelBg        = RGB(255, 255, 255);
        PanelBgHover   = RGB(232, 232, 240);
        ButtonBg       = RGB(248, 248, 252);
        ButtonBgHover  = RGB(228, 228, 238);
        ButtonBgActive = RGB(220, 200, 215);
        BorderSubtle   = RGB(190, 190, 204);
        TrackBg        = RGB(212, 212, 222);
        ThumbFill      = RGB(20, 20, 28);
        TextPrimary    = RGB(12, 12, 18);
        TextSecondary  = RGB(65, 65, 80);
        TextDim        = RGB(110, 110, 125);
    } else if (theme == ThemeId::ObsidianDark) {
        BgDark         = RGB(13, 14, 18);
        PanelBg        = RGB(20, 22, 28);
        PanelBgHover   = RGB(30, 33, 42);
        ButtonBg       = RGB(24, 26, 34);
        ButtonBgHover  = RGB(38, 41, 52);
        ButtonBgActive = accActiveBg;
        BorderSubtle   = RGB(48, 52, 66);
        TrackBg        = RGB(38, 42, 54);
        ThumbFill      = RGB(255, 255, 255);
        TextPrimary    = RGB(245, 246, 250);
        TextSecondary  = RGB(175, 180, 194);
        TextDim        = RGB(110, 115, 130);
    } else { // OledBlack
        BgDark         = RGB(0, 0, 0);
        PanelBg        = RGB(8, 8, 10);
        PanelBgHover   = RGB(18, 18, 22);
        ButtonBg       = RGB(12, 12, 16);
        ButtonBgHover  = RGB(28, 28, 34);
        ButtonBgActive = accActiveBg;
        BorderSubtle   = RGB(35, 35, 42);
        TrackBg        = RGB(26, 26, 32);
        ThumbFill      = RGB(255, 255, 255);
        TextPrimary    = RGB(255, 255, 255);
        TextSecondary  = RGB(170, 170, 180);
        TextDim        = RGB(105, 105, 115);
    }
}

const wchar_t* uiFontName() {
    return g_brandTypography ? L"Bahnschrift" : L"Segoe UI";
}

const wchar_t* brandFontName() {
    return g_brandTypography ? L"Bahnschrift" : L"Segoe UI";
}

bool isLightTheme() {
    return g_themeId == ThemeId::HighContrastLight;
}

} // namespace Theme
