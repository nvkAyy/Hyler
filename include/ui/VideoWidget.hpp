#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <functional>
#include <vector>

class VideoWidget {
public:
    enum class BackdropStyle {
        DitherWaves = 0,
        Particles = 1,
        FaultyTerminal = 2,
        GridMotion = 3,
        MinimalistOled = 4
    };

    VideoWidget();
    ~VideoWidget();

    bool create(HWND parentHwnd, int x, int y, int width, int height);
    HWND getHandle() const { return m_hWnd; }
    void setBounds(int x, int y, int width, int height);

    void setHasMedia(bool hasMedia);
    void setBackdropStyle(int style);
    int getBackdropStyle() const { return static_cast<int>(m_backdropStyle); }
    void refreshTheme();

    void setOnClick(std::function<void()> cb) { m_onClick = std::move(cb); }
    void setOnDoubleClick(std::function<void()> cb) { m_onDoubleClick = std::move(cb); }
    void setOnMouseMove(std::function<void()> cb) { m_onMouseMove = std::move(cb); }

private:
    static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
    void paintBackdrop(HDC hdc, int w, int h);
    void updateAnimationTimer();

    struct Particle {
        float x, y, vx, vy, r;
    };

    HWND m_hWnd{nullptr};
    std::function<void()> m_onClick;
    std::function<void()> m_onDoubleClick;
    std::function<void()> m_onMouseMove;
    POINT m_pressPos{0, 0};
    POINT m_mousePos{0, 0};

    bool m_hasMedia{false};
    BackdropStyle m_backdropStyle{BackdropStyle::Particles};
    double m_animTime{0.0};
    std::vector<Particle> m_particles;
    std::vector<DWORD> m_dibPixels;
};
