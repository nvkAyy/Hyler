#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace Theme {
    enum class ThemeId {
        ObsidianDark = 0,
        OledBlack = 1,
        HighContrastLight = 2
    };

    enum class AccentId {
        NeonPink = 0,
        CyberCyan = 1,
        ElectricViolet = 2,
        Emerald = 3,
        Amber = 4
    };

    enum class MotionProfile {
        Balanced = 0,
        Showcase = 1,
        Reduced = 2
    };

    // Active dynamic theme colors (solid colors, no gradients)
    inline COLORREF BgDark           = RGB(0, 0, 0);
    inline COLORREF PanelBg          = RGB(8, 8, 10);
    inline COLORREF PanelBgHover     = RGB(18, 18, 22);
    inline COLORREF ButtonBg         = RGB(12, 12, 16);
    inline COLORREF ButtonBgHover    = RGB(28, 28, 34);
    inline COLORREF ButtonBgActive   = RGB(38, 14, 26);

    inline COLORREF NeonPink         = RGB(168, 85, 247);
    inline COLORREF NeonPinkHover    = RGB(192, 132, 252);
    inline COLORREF BorderNormal     = RGB(168, 85, 247);
    inline COLORREF BorderSubtle     = RGB(35, 35, 42);
    inline COLORREF BorderActive     = RGB(168, 85, 247);
    inline COLORREF TrackBg          = RGB(26, 26, 32);
    inline COLORREF TrackFill        = RGB(168, 85, 247);
    inline COLORREF ThumbFill        = RGB(255, 255, 255);

    inline COLORREF TextPrimary      = RGB(255, 255, 255);
    inline COLORREF TextSecondary    = RGB(170, 170, 180);
    inline COLORREF TextDim          = RGB(105, 105, 115);
    inline COLORREF TextAccent       = RGB(168, 85, 247);

    inline COLORREF StatusSuccess    = RGB(46, 213, 115);
    inline COLORREF StatusDanger     = RGB(255, 71, 87);

    inline ThemeId g_themeId         = ThemeId::OledBlack;
    inline AccentId g_accentId       = AccentId::ElectricViolet;
    inline MotionProfile g_motion    = MotionProfile::Balanced;
    inline bool g_brandTypography    = true;

    void apply(ThemeId theme, AccentId accent, MotionProfile motion, bool brandTypography);
    const wchar_t* uiFontName();
    const wchar_t* brandFontName();
    bool isLightTheme();
}
