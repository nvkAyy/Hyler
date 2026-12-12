#include "core/PlaylistModel.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <numeric>
#include <random>

namespace fs = std::filesystem;

namespace {
std::string deriveDisplayTitle(const std::string& filePath) {
    if (filePath.find("://") != std::string::npos || filePath.rfind("www.", 0) == 0) {
        return filePath;
    }
    try {
        std::string name = fs::u8path(filePath).filename().string();
        return name.empty() ? filePath : name;
    } catch (...) {
        return filePath;
    }
}
} // namespace

PlaylistModel::PlaylistModel() = default;

void PlaylistModel::addFile(const std::string& filePath, const std::string& title) {
    if (filePath.empty()) return;
    std::string disp = title.empty() ? deriveDisplayTitle(filePath) : title;
    m_items.push_back({filePath, disp});
    if (m_currentIndex == -1) {
        m_currentIndex = 0;
    }
    rebuildPlayOrder(true);
}

void PlaylistModel::addFiles(const std::vector<std::string>& filePaths) {
    for (const auto& p : filePaths) {
        if (p.empty()) continue;
        m_items.push_back({p, deriveDisplayTitle(p)});
    }
    if (m_currentIndex == -1 && !m_items.empty()) {
        m_currentIndex = 0;
    }
    rebuildPlayOrder(true);
}

void PlaylistModel::setPlaylist(const std::vector<std::string>& filePaths, int startIndex) {
    m_items.clear();
    m_playOrder.clear();
    m_currentIndex = -1;
    for (const auto& p : filePaths) {
        if (p.empty()) continue;
        m_items.push_back({p, deriveDisplayTitle(p)});
    }
    if (!m_items.empty()) {
        m_currentIndex = (startIndex >= 0 && startIndex < static_cast<int>(m_items.size())) ? startIndex : 0;
    }
    rebuildPlayOrder(true);
}

void PlaylistModel::setPlaylistItems(const std::vector<PlaylistItem>& items, int startIndex) {
    m_items.clear();
    m_playOrder.clear();
    m_currentIndex = -1;
    for (const auto& it : items) {
        if (it.filePath.empty()) continue;
        std::string disp = it.title.empty() ? deriveDisplayTitle(it.filePath) : it.title;
        m_items.push_back({it.filePath, disp});
    }
    if (!m_items.empty()) {
        m_currentIndex = (startIndex >= 0 && startIndex < static_cast<int>(m_items.size())) ? startIndex : 0;
    }
    rebuildPlayOrder(true);
}

void PlaylistModel::updateTitle(const std::string& filePath, const std::string& title) {
    if (filePath.empty() || title.empty()) return;
    for (auto& item : m_items) {
        if (item.filePath == filePath) {
            item.title = title;
        }
    }
}

bool PlaylistModel::loadM3u(const std::string& m3uPath) {
    std::ifstream in(fs::u8path(m3uPath));
    if (!in.is_open()) return false;

    fs::path baseDir = fs::u8path(m3uPath).parent_path();
    std::vector<PlaylistItem> entries;
    std::string pendingTitle;
    std::string line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) {
            line.pop_back();
        }
        size_t start = line.find_first_not_of(" \t");
        if (start == std::string::npos) continue;
        line = line.substr(start);
        if (line.empty()) continue;

        if (line.rfind("#EXTINF:", 0) == 0) {
            size_t comma = line.find(',');
            if (comma != std::string::npos && comma + 1 < line.size()) {
                pendingTitle = line.substr(comma + 1);
            }
            continue;
        }
        if (line[0] == '#') continue;

        std::string resolved = line;
        if (line.find("://") == std::string::npos) {
            fs::path entryPath = fs::u8path(line);
            if (entryPath.is_relative()) {
                entryPath = baseDir / entryPath;
            }
            auto u8 = entryPath.u8string();
            resolved.assign(reinterpret_cast<const char*>(u8.data()), u8.size());
        }
        std::string title = pendingTitle.empty() ? deriveDisplayTitle(resolved) : pendingTitle;
        entries.push_back({resolved, title});
        pendingTitle.clear();
    }

    setPlaylistItems(entries, 0);
    return !entries.empty();
}

bool PlaylistModel::saveM3u(const std::string& m3uPath) const {
    std::error_code ec;
    fs::path p = fs::u8path(m3uPath);
    if (p.has_parent_path()) {
        fs::create_directories(p.parent_path(), ec);
    }
    std::ofstream out(p, std::ios::trunc);
    if (!out.is_open()) return false;

    out << "#EXTM3U\n";
    for (const auto& item : m_items) {
        out << "#EXTINF:-1," << item.title << "\n";
        out << item.filePath << "\n";
    }
    return true;
}

void PlaylistModel::removeAt(int index) {
    if (index < 0 || index >= static_cast<int>(m_items.size())) return;
    m_items.erase(m_items.begin() + index);
    if (m_currentIndex >= static_cast<int>(m_items.size())) {
        m_currentIndex = static_cast<int>(m_items.size()) - 1;
    }
    rebuildPlayOrder(true);
}

void PlaylistModel::clear() {
    m_items.clear();
    m_playOrder.clear();
    m_currentIndex = -1;
}

const PlaylistItem* PlaylistModel::getItem(int index) const {
    if (index >= 0 && index < static_cast<int>(m_items.size())) {
        return &m_items[index];
    }
    return nullptr;
}

void PlaylistModel::setCurrentIndex(int index) {
    if (index >= 0 && index < static_cast<int>(m_items.size())) {
        m_currentIndex = index;
    }
}

void PlaylistModel::setShuffle(bool enabled) {
    if (m_shuffled == enabled) return;
    m_shuffled = enabled;
    rebuildPlayOrder(true);
}

void PlaylistModel::rebuildPlayOrder(bool keepCurrentFirst) {
    int n = static_cast<int>(m_items.size());
    m_playOrder.resize(n);
    std::iota(m_playOrder.begin(), m_playOrder.end(), 0);

    if (!m_shuffled || n <= 1) return;

    std::random_device rd;
    std::mt19937 rng(rd());
    std::shuffle(m_playOrder.begin(), m_playOrder.end(), rng);

    if (keepCurrentFirst && m_currentIndex >= 0 && m_currentIndex < n) {
        auto it = std::find(m_playOrder.begin(), m_playOrder.end(), m_currentIndex);
        if (it != m_playOrder.end() && it != m_playOrder.begin()) {
            std::iter_swap(m_playOrder.begin(), it);
        }
    }
}

int PlaylistModel::findOrderPos(int itemIndex) const {
    for (int i = 0; i < static_cast<int>(m_playOrder.size()); ++i) {
        if (m_playOrder[i] == itemIndex) return i;
    }
    return -1;
}

bool PlaylistModel::hasNext(bool wrapAround) const {
    if (m_items.empty()) return false;
    if (wrapAround) return true;
    int pos = findOrderPos(m_currentIndex);
    return pos >= 0 && pos + 1 < static_cast<int>(m_playOrder.size());
}

bool PlaylistModel::hasPrevious(bool wrapAround) const {
    if (m_items.empty()) return false;
    if (wrapAround) return true;
    int pos = findOrderPos(m_currentIndex);
    return pos > 0;
}

std::string PlaylistModel::next(bool wrapAround) {
    if (m_items.empty() || m_playOrder.empty()) return "";
    int pos = findOrderPos(m_currentIndex);
    if (pos < 0) pos = 0;

    if (pos + 1 < static_cast<int>(m_playOrder.size())) {
        m_currentIndex = m_playOrder[pos + 1];
        return currentTrack();
    }
    if (wrapAround) {
        if (m_shuffled && m_items.size() > 1) {
            int prevTrack = m_currentIndex;
            rebuildPlayOrder(false);
            if (m_playOrder[0] == prevTrack && m_playOrder.size() > 1) {
                std::swap(m_playOrder[0], m_playOrder[1]);
            }
        }
        m_currentIndex = m_playOrder[0];
        return currentTrack();
    }
    return "";
}

std::string PlaylistModel::previous(bool wrapAround) {
    if (m_items.empty() || m_playOrder.empty()) return "";
    int pos = findOrderPos(m_currentIndex);
    if (pos < 0) pos = 0;

    if (pos > 0) {
        m_currentIndex = m_playOrder[pos - 1];
        return currentTrack();
    }
    if (wrapAround) {
        m_currentIndex = m_playOrder.back();
        return currentTrack();
    }
    return "";
}

std::string PlaylistModel::currentTrack() const {
    if (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_items.size())) {
        return m_items[m_currentIndex].filePath;
    }
    return "";
}
