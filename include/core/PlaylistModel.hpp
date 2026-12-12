#pragma once

#include <string>
#include <vector>

struct PlaylistItem {
    std::string filePath;
    std::string title;
};

class PlaylistModel {
public:
    PlaylistModel();

    void addFile(const std::string& filePath, const std::string& title = "");
    void addFiles(const std::vector<std::string>& filePaths);
    void setPlaylist(const std::vector<std::string>& filePaths, int startIndex = 0);
    void setPlaylistItems(const std::vector<PlaylistItem>& items, int startIndex = 0);
    void updateTitle(const std::string& filePath, const std::string& title);
    bool loadM3u(const std::string& m3uPath);
    bool saveM3u(const std::string& m3uPath) const;
    void removeAt(int index);
    void clear();

    int rowCount() const { return static_cast<int>(m_items.size()); }
    const PlaylistItem* getItem(int index) const;

    int currentIndex() const { return m_currentIndex; }
    void setCurrentIndex(int index);

    void setShuffle(bool enabled);
    bool isShuffled() const { return m_shuffled; }

    std::string next(bool wrapAround = false);
    std::string previous(bool wrapAround = false);
    std::string currentTrack() const;
    bool hasNext(bool wrapAround = false) const;
    bool hasPrevious(bool wrapAround = false) const;

private:
    void rebuildPlayOrder(bool keepCurrentFirst);
    int findOrderPos(int itemIndex) const;

    std::vector<PlaylistItem> m_items;
    std::vector<int> m_playOrder;
    int m_currentIndex{-1};
    bool m_shuffled{false};
};
