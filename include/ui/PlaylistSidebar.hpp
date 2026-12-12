#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <functional>
#include <string>
#include <vector>
#include "core/PlaylistModel.hpp"

class PlaylistSidebar {
public:
    PlaylistSidebar();
    ~PlaylistSidebar();

    bool create(HWND parentHwnd, int x, int y, int width, int height);
    void setBounds(int x, int y, int width, int height);
    void show(bool visible);
    bool isVisible() const { return m_visible; }
    int getWidth() const { return 280; }

    void syncFromModel(const PlaylistModel& model);
    void setPlaylistNames(const std::vector<std::string>& names, const std::string& activeName);
    void refreshTheme();

    void setOnPlayIndex(std::function<void(int)> cb) { m_onPlayIndex = std::move(cb); }
    void setOnRemoveIndex(std::function<void(int)> cb) { m_onRemoveIndex = std::move(cb); }
    void setOnAddFiles(std::function<void()> cb) { m_onAddFiles = std::move(cb); }
    void setOnClearAll(std::function<void()> cb) { m_onClearAll = std::move(cb); }
    void setOnSelectPlaylist(std::function<void(const std::string&)> cb) { m_onSelectPlaylist = std::move(cb); }
    void setOnNewPlaylist(std::function<void()> cb) { m_onNewPlaylist = std::move(cb); }
    void setOnDeletePlaylist(std::function<void()> cb) { m_onDeletePlaylist = std::move(cb); }
    void setOnImportYouTube(std::function<void()> cb) { m_onImportYouTube = std::move(cb); }

private:
    static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp);
    void applyFilter();
    void layoutChildren(int w, int h);

    HWND m_hWnd{nullptr};
    HWND m_hPlaylistCombo{nullptr};
    HWND m_hBtnNewPl{nullptr};
    HWND m_hBtnDelPl{nullptr};
    HWND m_hSearchEdit{nullptr};
    HWND m_hListBox{nullptr};
    HWND m_hBtnImportYt{nullptr};
    HWND m_hBtnAdd{nullptr};
    HWND m_hBtnRemove{nullptr};
    HWND m_hBtnClear{nullptr};

    HFONT m_hFont{nullptr};
    HFONT m_hTitleFont{nullptr};
    HBRUSH m_hBgBrush{nullptr};
    HBRUSH m_hPanelBrush{nullptr};

    bool m_visible{false};
    struct Entry {
        int modelIndex;
        std::wstring display;
        bool isCurrent;
    };
    std::vector<Entry> m_allEntries;
    std::vector<Entry> m_filteredEntries;
    std::vector<std::string> m_playlistNames;

    std::function<void(int)> m_onPlayIndex;
    std::function<void(int)> m_onRemoveIndex;
    std::function<void()> m_onAddFiles;
    std::function<void()> m_onClearAll;
    std::function<void(const std::string&)> m_onSelectPlaylist;
    std::function<void()> m_onNewPlaylist;
    std::function<void()> m_onDeletePlaylist;
    std::function<void()> m_onImportYouTube;
};
