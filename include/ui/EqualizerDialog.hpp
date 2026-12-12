#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commctrl.h>
#include <functional>
#include <vector>

class EqualizerDialog {
public:
    EqualizerDialog();
    ~EqualizerDialog();

    bool show(HWND parentHwnd);
    void hide();
    bool isVisible() const;
    void refreshTheme();

    void setBandGains(const std::vector<double>& gains);
    void setPreamp(double db);

    void setOnBandGainChanged(std::function<void(int band, double gainDb)> cb) {
        m_onBandGainChanged = std::move(cb);
    }
    void setOnPreampChanged(std::function<void(double preampDb)> cb) {
        m_onPreampChanged = std::move(cb);
    }
    void setOnAllChanged(std::function<void(double preampDb, const std::vector<double>& gains)> cb) {
        m_onAllChanged = std::move(cb);
    }
    void setOnReset(std::function<void()> cb) {
        m_onReset = std::move(cb);
    }

private:
    static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
    void createControls();
    void applyPreset(int presetIdx);

    HWND m_hWnd{nullptr};
    HWND m_parentHwnd{nullptr};
    HWND m_btnReset{nullptr};
    HWND m_comboPreset{nullptr};
    HWND m_preampSlider{nullptr};
    HWND m_preampLabel{nullptr};
    std::vector<HWND> m_sliders;
    std::vector<HWND> m_labels;

    HFONT m_hFont{nullptr};
    HBRUSH m_hBgBrush{nullptr};
    HBRUSH m_hPanelBrush{nullptr};

    double m_preamp{0.0};
    std::vector<double> m_gains;
    std::function<void(int band, double gainDb)> m_onBandGainChanged;
    std::function<void(double preampDb)> m_onPreampChanged;
    std::function<void(double preampDb, const std::vector<double>& gains)> m_onAllChanged;
    std::function<void()> m_onReset;
};
