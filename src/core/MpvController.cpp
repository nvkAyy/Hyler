#include "core/MpvController.hpp"
#include <filesystem>
#include <iostream>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <algorithm>
#include <shlwapi.h>

namespace fs = std::filesystem;

namespace {

std::string getExeDirectory() {
    wchar_t buffer[MAX_PATH];
    GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    PathRemoveFileSpecW(buffer);
    
    // Convert to UTF-8
    int len = WideCharToMultiByte(CP_UTF8, 0, buffer, -1, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return "";
    std::string result(len - 1, 0);
    WideCharToMultiByte(CP_UTF8, 0, buffer, -1, &result[0], len, nullptr, nullptr);
    return result;
}

std::string findFile(const std::string& filename) {
    std::string appDir = getExeDirectory();
    std::vector<fs::path> candidates = {
        fs::path(appDir) / filename,
        fs::current_path() / filename,
        fs::path(appDir) / ".." / ".." / "mpv-dev" / filename,
        fs::current_path() / "mpv-dev" / filename,
        fs::current_path() / "build" / "Debug" / filename,
        fs::current_path() / "build" / "Release" / filename
    };

    for (const auto& path : candidates) {
        std::error_code ec;
        if (fs::exists(path, ec)) {
            return path.lexically_normal().string();
        }
    }

    // Check system PATH
    wchar_t found[MAX_PATH];
    std::wstring wFilename(filename.begin(), filename.end());
    if (SearchPathW(nullptr, wFilename.c_str(), nullptr, MAX_PATH, found, nullptr) > 0) {
        int len = WideCharToMultiByte(CP_UTF8, 0, found, -1, nullptr, 0, nullptr, nullptr);
        if (len > 0) {
            std::string result(len - 1, 0);
            WideCharToMultiByte(CP_UTF8, 0, found, -1, &result[0], len, nullptr, nullptr);
            return result;
        }
    }

    return "";
}

std::string normalizePath(const std::string& path) {
    std::string norm = path;
    for (char& c : norm) {
        if (c == '\\') c = '/';
    }
    return norm;
}

} // namespace

MpvController::MpvController() = default;

MpvController::~MpvController() {
    if (m_mpv) {
        mpv_terminate_destroy(m_mpv);
        m_mpv = nullptr;
    }
}

void MpvController::setCallbacks(Callbacks cbs) {
    m_callbacks = std::move(cbs);
}

void MpvController::onMpvWakeup(void* ctx) {
    auto* self = static_cast<MpvController*>(ctx);
    if (self && self->m_notifyHwnd && IsWindow(self->m_notifyHwnd)) {
        PostMessageW(self->m_notifyHwnd, WM_MPV_WAKEUP, 0, 0);
    }
}

bool MpvController::initialize(HWND videoHwnd, HWND notifyHwnd) {
    m_notifyHwnd = notifyHwnd;
    m_mpv = mpv_create();
    if (!m_mpv) {
        return false;
    }

    if (videoHwnd) {
        int64_t wid = reinterpret_cast<int64_t>(videoHwnd);
        mpv_set_option(m_mpv, "wid", MPV_FORMAT_INT64, &wid);
    }

    // Configure yt-dlp path
    std::string ytdlPath = findFile("yt-dlp.exe");
    if (!ytdlPath.empty()) {
        std::string scriptOpt = "ytdl_hook-ytdl_path=" + normalizePath(ytdlPath);
        mpv_set_option_string(m_mpv, "script-opts", scriptOpt.c_str());
    }

    // Video output and hardware acceleration (Ultra-low latency D3D11 + auto-safe hwdec)
    mpv_set_option_string(m_mpv, "vo", "gpu");
    mpv_set_option_string(m_mpv, "gpu-context", "d3d11");
    mpv_set_option_string(m_mpv, "hwdec", "auto-safe");
    mpv_set_option_string(m_mpv, "hr-seek", "default");
    mpv_set_option_string(m_mpv, "demuxer-max-bytes", "150M");
    mpv_set_option_string(m_mpv, "demuxer-readahead-secs", "20");
    mpv_set_option_string(m_mpv, "ytdl", "yes");
    mpv_set_option_string(m_mpv, "load-scripts", "yes");
    mpv_set_option_string(m_mpv, "ytdl-format", "bestvideo+bestaudio/best");

    // Screenshot quality options
    mpv_set_option_string(m_mpv, "screenshot-format", "png");
    mpv_set_option_string(m_mpv, "screenshot-high-bit-depth", "no");
    mpv_set_option_string(m_mpv, "screenshot-png-compression", "1");

    // Pass keyboard and mouse handling to host Win32 window
    mpv_set_option_string(m_mpv, "input-default-bindings", "no");
    mpv_set_option_string(m_mpv, "input-vo-keyboard", "no");
    mpv_set_option_string(m_mpv, "input-cursor", "no");

    std::string cookiesPath = findFile("cookies.txt");
    if (!cookiesPath.empty()) {
        std::string rawOpts = "cookies=" + normalizePath(cookiesPath);
        mpv_set_option_string(m_mpv, "ytdl-raw-options", rawOpts.c_str());
    }

    if (mpv_initialize(m_mpv) < 0) {
        mpv_terminate_destroy(m_mpv);
        m_mpv = nullptr;
        return false;
    }

    mpv_request_log_messages(m_mpv, "info");
    mpv_set_wakeup_callback(m_mpv, onMpvWakeup, this);

    mpv_observe_property(m_mpv, 0, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, 0, "volume", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "speed", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, 0, "media-title", MPV_FORMAT_STRING);
    mpv_observe_property(m_mpv, 0, "dwidth", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, 0, "dheight", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, 0, "video-format", MPV_FORMAT_STRING);
    mpv_observe_property(m_mpv, 0, "estimated-vf-fps", MPV_FORMAT_DOUBLE);

    return true;
}

void MpvController::loadFile(const std::string& pathOrUrl) {
    if (!m_mpv || pathOrUrl.empty()) return;
    m_currentMedia = pathOrUrl;
    m_videoWidth = 0;
    m_videoHeight = 0;
    m_videoFormat.clear();
    m_fps = 0.0;

    mpv_set_property_string(m_mpv, "start", "none");
    const char* args[] = { "loadfile", pathOrUrl.c_str(), nullptr };
    int err = mpv_command_async(m_mpv, 0, args);
    if (err < 0) {
        if (m_callbacks.onPlaybackError) {
            m_callbacks.onPlaybackError(std::string("Failed to load: ") + mpv_error_string(err));
        }
    } else {
        if (m_callbacks.onFileLoaded) {
            m_callbacks.onFileLoaded(pathOrUrl);
        }
    }
}

void MpvController::reloadCurrent(double startSeconds) {
    if (!m_mpv || m_currentMedia.empty()) return;
    if (startSeconds >= 0.0) {
        std::string startStr = std::to_string(startSeconds);
        mpv_set_property_string(m_mpv, "start", startStr.c_str());
    } else {
        mpv_set_property_string(m_mpv, "start", "none");
    }
    const char* args[] = { "loadfile", m_currentMedia.c_str(), "replace", nullptr };
    mpv_command_async(m_mpv, 0, args);
}

void MpvController::setLoopFile(bool loop) {
    if (!m_mpv) return;
    mpv_set_property_string(m_mpv, "loop-file", loop ? "inf" : "no");
}

void MpvController::togglePlayPause() {
    if (!m_mpv) return;
    int flag = m_paused ? 0 : 1;
    m_paused = (flag != 0);
    mpv_set_property(m_mpv, "pause", MPV_FORMAT_FLAG, &flag);
    if (m_callbacks.onPlaybackState) {
        m_callbacks.onPlaybackState(!m_paused);
    }
}

void MpvController::setPause(bool pause) {
    if (!m_mpv) return;
    if (m_paused == pause) return;
    m_paused = pause;
    int flag = pause ? 1 : 0;
    mpv_set_property(m_mpv, "pause", MPV_FORMAT_FLAG, &flag);
    if (m_callbacks.onPlaybackState) {
        m_callbacks.onPlaybackState(!m_paused);
    }
}

void MpvController::seek(double seconds) {
    if (!m_mpv) return;
    std::string secStr = std::to_string(seconds);
    const char* args[] = { "seek", secStr.c_str(), "absolute", nullptr };
    mpv_command_async(m_mpv, 0, args);
}

void MpvController::seekRelative(double offsetSeconds) {
    if (!m_mpv) return;
    std::string secStr = std::to_string(offsetSeconds);
    const char* args[] = { "seek", secStr.c_str(), "relative", nullptr };
    mpv_command_async(m_mpv, 0, args);
}

void MpvController::seekPercent(int percent) {
    if (!m_mpv) return;
    if (percent < 0) percent = 0;
    if (percent > 99) percent = 99;
    std::string pctStr = std::to_string(percent);
    const char* args[] = { "seek", pctStr.c_str(), "absolute-percent", nullptr };
    mpv_command_async(m_mpv, 0, args);
}

void MpvController::frameStepForward() {
    if (!m_mpv) return;
    const char* args[] = { "frame-step", nullptr };
    mpv_command_async(m_mpv, 0, args);
}

void MpvController::frameStepBackward() {
    if (!m_mpv) return;
    const char* args[] = { "frame-back-step", nullptr };
    mpv_command_async(m_mpv, 0, args);
}

void MpvController::setVolume(double volume) {
    if (!m_mpv) return;
    if (volume < 0.0) volume = 0.0;
    if (volume > 150.0) volume = 150.0;
    mpv_set_property_async(m_mpv, 0, "volume", MPV_FORMAT_DOUBLE, &volume);
}

void MpvController::changeVolumeRelative(double delta) {
    setVolume(m_volume + delta);
}

void MpvController::setEqualizerGain(int bandIndex, double gainDb) {
    if (bandIndex >= 0 && bandIndex < 10) {
        m_eqGains[bandIndex] = gainDb;
        applyAudioFilters();
    }
}

void MpvController::setEqualizerAll(double preampDb, const std::vector<double>& gains) {
    m_eqPreamp = preampDb;
    for (int i = 0; i < 10; ++i) {
        m_eqGains[i] = (i < static_cast<int>(gains.size())) ? gains[i] : 0.0;
    }
    applyAudioFilters();
}

void MpvController::setPreamp(double db) {
    m_eqPreamp = db;
    applyAudioFilters();
}

void MpvController::applyAudioFilters() {
    if (!m_mpv) return;
    bool allZero = (std::abs(m_eqPreamp) < 0.05);
    for (int i = 0; i < 10; ++i) {
        if (std::abs(m_eqGains[i]) >= 0.05) {
            allZero = false;
            break;
        }
    }
    if (allZero) {
        mpv_set_property_string(m_mpv, "af", "");
        return;
    }

    static const int freqs[10] = { 31, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000 };
    std::ostringstream ss;
    if (std::abs(m_eqPreamp) >= 0.05) {
        ss << "lavfi=[volume=" << m_eqPreamp << "dB]";
    }
    for (int i = 0; i < 10; ++i) {
        if (std::abs(m_eqGains[i]) >= 0.05) {
            if (ss.tellp() > 0) ss << ",";
            ss << "lavfi=[equalizer=f=" << freqs[i] << ":t=o:w=1:g=" << m_eqGains[i] << "]";
        }
    }
    std::string afStr = ss.str();
    mpv_set_property_string(m_mpv, "af", afStr.c_str());
}

void MpvController::setVideoQuality(const std::string& quality) {
    m_qualityPreset = quality;
    std::string format;
    if (quality == "4k") {
        format = "bestvideo[height<=2160]+bestaudio/best";
    } else if (quality == "1440p") {
        format = "bestvideo[height<=1440]+bestaudio/best";
    } else if (quality == "1080p") {
        format = "bestvideo[height<=1080]+bestaudio/best";
    } else if (quality == "720p") {
        format = "bestvideo[height<=720]+bestaudio/best";
    } else if (quality == "480p") {
        format = "bestvideo[height<=480]+bestaudio/best";
    } else if (quality == "360p") {
        format = "bestvideo[height<=360]+bestaudio/best";
    } else if (quality == "lowest") {
        format = "worstvideo+worstaudio/worst";
    } else { // "auto"
        format = "bestvideo+bestaudio/best";
    }

    if (m_mpv) {
        mpv_set_property_string(m_mpv, "ytdl-format", format.c_str());

        // If currently playing a URL, seamlessly re-load at current position
        if (!m_currentMedia.empty() && 
            (m_currentMedia.rfind("http://", 0) == 0 || m_currentMedia.rfind("https://", 0) == 0)) {
            double curPos = m_position;
            std::string startSec = std::to_string(curPos);
            mpv_set_property_string(m_mpv, "start", startSec.c_str());
            const char* args[] = { "loadfile", m_currentMedia.c_str(), "replace", nullptr };
            mpv_command_async(m_mpv, 0, args);
        }
    }
}

void MpvController::cycleSubtitles() {
    if (!m_mpv) return;
    const char* args[] = { "cycle", "sub", nullptr };
    mpv_command_async(m_mpv, 0, args);
}

void MpvController::toggleSubtitles(bool visible) {
    if (!m_mpv) return;
    int flag = visible ? 1 : 0;
    mpv_set_property(m_mpv, "sub-visibility", MPV_FORMAT_FLAG, &flag);
}

void MpvController::adjustSubDelay(double deltaSeconds) {
    if (!m_mpv) return;
    double cur = getSubDelay();
    cur += deltaSeconds;
    mpv_set_property(m_mpv, "sub-delay", MPV_FORMAT_DOUBLE, &cur);
}

void MpvController::resetSubDelay() {
    if (!m_mpv) return;
    double zero = 0.0;
    mpv_set_property(m_mpv, "sub-delay", MPV_FORMAT_DOUBLE, &zero);
}

double MpvController::getSubDelay() const {
    if (!m_mpv) return 0.0;
    double val = 0.0;
    mpv_get_property(m_mpv, "sub-delay", MPV_FORMAT_DOUBLE, &val);
    return val;
}

void MpvController::setSubStyle(int fontSize, const std::string& colorHex, int bgOpacityPercent) {
    if (!m_mpv) return;
    int64_t fs = fontSize;
    mpv_set_property(m_mpv, "sub-font-size", MPV_FORMAT_INT64, &fs);
    if (!colorHex.empty()) {
        mpv_set_property_string(m_mpv, "sub-color", colorHex.c_str());
    }
    int alpha = static_cast<int>(255 * (100 - std::max(0, std::min(100, bgOpacityPercent))) / 100.0);
    std::ostringstream ss;
    ss << "#";
    ss << std::hex << std::uppercase << std::setw(2) << std::setfill('0') << alpha << "000000";
    // Note: mpv sub-back-color uses #AARRGGBB where 00 is opaque or FF is transparent?
    // In mpv ASS/sub-back-color: #RRGGBB or #AARRGGBB where FF = opaque in RGBA or 0..1 alpha:
    // Actually mpv color format is #AARRGGBB or r/g/b/a! Let's use "0/0/0/a" float format which is unambiguous in mpv!
    double aFloat = std::max(0, std::min(100, bgOpacityPercent)) / 100.0;
    std::ostringstream bgSs;
    bgSs << "0.0/0.0/0.0/" << std::fixed << std::setprecision(2) << aFloat;
    mpv_set_property_string(m_mpv, "sub-back-color", bgSs.str().c_str());
}

std::string MpvController::getSubtitleTrackInfo() const {
    if (!m_mpv) return "None";
    int64_t sid = 0;
    mpv_get_property(m_mpv, "sid", MPV_FORMAT_INT64, &sid);
    if (sid <= 0) return "Off";
    char* title = nullptr;
    mpv_get_property(m_mpv, "current-tracks/sub/title", MPV_FORMAT_STRING, &title);
    char* lang = nullptr;
    mpv_get_property(m_mpv, "current-tracks/sub/lang", MPV_FORMAT_STRING, &lang);
    std::string res = "Track #" + std::to_string(sid);
    if (lang && *lang) res += std::string(" [") + lang + "]";
    if (title && *title) res += std::string(" ") + title;
    if (title) mpv_free(title);
    if (lang) mpv_free(lang);
    return res;
}

void MpvController::cycleAudioTrack() {
    if (!m_mpv) return;
    const char* args[] = { "cycle", "audio", nullptr };
    mpv_command(m_mpv, args);
}

std::string MpvController::getAudioTrackInfo() const {
    if (!m_mpv) return "Default";
    int64_t aid = 0;
    mpv_get_property(m_mpv, "aid", MPV_FORMAT_INT64, &aid);
    if (aid <= 0) return "Muted / None";
    char* title = nullptr;
    mpv_get_property(m_mpv, "current-tracks/audio/title", MPV_FORMAT_STRING, &title);
    char* lang = nullptr;
    mpv_get_property(m_mpv, "current-tracks/audio/lang", MPV_FORMAT_STRING, &lang);
    std::string res = "Audio #" + std::to_string(aid);
    if (lang && *lang) res += std::string(" [") + lang + "]";
    if (title && *title) res += std::string(" ") + title;
    if (title) mpv_free(title);
    if (lang) mpv_free(lang);
    return res;
}

void MpvController::adjustSpeed(double delta) {
    if (!m_mpv) return;
    double next = m_speed + delta;
    if (next < 0.25) next = 0.25;
    if (next > 3.0) next = 3.0;
    // Snap to 2 decimals
    next = std::round(next * 100.0) / 100.0;
    m_speed = next;
    mpv_set_property_async(m_mpv, 0, "speed", MPV_FORMAT_DOUBLE, &m_speed);
    if (m_callbacks.onSpeedChanged) {
        m_callbacks.onSpeedChanged(m_speed);
    }
}

void MpvController::setAbLoopA() {
    if (!m_mpv) return;
    m_abLoopA = m_position;
    mpv_set_property(m_mpv, "ab-loop-a", MPV_FORMAT_DOUBLE, &m_abLoopA);
    mpv_set_property_string(m_mpv, "ab-loop-b", "no");
    m_abLoopState = 1;
}

void MpvController::setAbLoopB() {
    if (!m_mpv) return;
    m_abLoopB = m_position;
    if (m_abLoopB <= m_abLoopA + 0.1) {
        m_abLoopB = m_abLoopA + 1.0;
    }
    mpv_set_property(m_mpv, "ab-loop-b", MPV_FORMAT_DOUBLE, &m_abLoopB);
    m_abLoopState = 2;
}

void MpvController::clearAbLoop() {
    if (!m_mpv) return;
    mpv_set_property_string(m_mpv, "ab-loop-a", "no");
    mpv_set_property_string(m_mpv, "ab-loop-b", "no");
    m_abLoopState = 0;
    m_abLoopA = 0.0;
    m_abLoopB = 0.0;
}

bool MpvController::toggleRecording(const std::string& outPath) {
    if (!m_mpv) return false;
    if (m_isRecording) {
        mpv_set_property_string(m_mpv, "stream-record", "");
        m_isRecording = false;
    } else {
        std::string norm = normalizePath(outPath);
        int rc = mpv_set_property_string(m_mpv, "stream-record", norm.c_str());
        m_isRecording = (rc >= 0);
    }
    return m_isRecording;
}

void MpvController::cycleSpeed() {
    if (!m_mpv) return;
    static const double speeds[] = { 1.0, 1.25, 1.5, 2.0, 0.5, 0.75 };
    int nextIdx = 0;
    for (size_t i = 0; i < sizeof(speeds)/sizeof(speeds[0]); ++i) {
        if (std::abs(m_speed - speeds[i]) < 0.05) {
            nextIdx = (static_cast<int>(i) + 1) % (sizeof(speeds)/sizeof(speeds[0]));
            break;
        }
    }
    m_speed = speeds[nextIdx];
    mpv_set_property_async(m_mpv, 0, "speed", MPV_FORMAT_DOUBLE, &m_speed);
    if (m_callbacks.onSpeedChanged) {
        m_callbacks.onSpeedChanged(m_speed);
    }
}

void MpvController::takeScreenshot(const std::string& filePath) {
    if (!m_mpv) return;
    std::string normPath = normalizePath(filePath);
    const char* args[] = { "screenshot-to-file", normPath.c_str(), "subtitles", nullptr };
    int err = mpv_command_async(m_mpv, 0, args);
    if (err < 0) {
        if (m_callbacks.onPlaybackError) {
            m_callbacks.onPlaybackError(std::string("Screenshot failed: ") + mpv_error_string(err));
        }
    } else {
        if (m_callbacks.onScreenshotTaken) {
            m_callbacks.onScreenshotTaken(normPath);
        }
    }
}

std::string MpvController::getResolutionLabel() const {
    int64_t w = m_videoWidth;
    int64_t h = m_videoHeight;
    if ((w <= 0 || h <= 0) && m_mpv) {
        mpv_get_property(m_mpv, "dwidth", MPV_FORMAT_INT64, &w);
        mpv_get_property(m_mpv, "dheight", MPV_FORMAT_INT64, &h);
    }
    if (w <= 0 || h <= 0) return "";

    std::string dims = std::to_string(w) + "×" + std::to_string(h);
    if (h >= 2160) return "4K UHD (" + dims + ")";
    if (h >= 1440) return "1440p 2K (" + dims + ")";
    if (h >= 1080) return "1080p FHD (" + dims + ")";
    if (h >= 720)  return "720p HD (" + dims + ")";
    if (h >= 480)  return "480p SD (" + dims + ")";
    return std::to_string(h) + "p (" + dims + ")";
}

std::string MpvController::getShortResolution() const {
    int64_t h = m_videoHeight;
    if (h <= 0 && m_mpv) {
        mpv_get_property(m_mpv, "dheight", MPV_FORMAT_INT64, &h);
    }
    if (h <= 0) return "";
    if (h >= 2160) return "4K";
    if (h >= 1440) return "1440p";
    if (h >= 1080) return "1080p";
    if (h >= 720)  return "720p";
    if (h >= 480)  return "480p";
    return std::to_string(h) + "p";
}

std::string MpvController::getPlaybackInfoString() const {
    std::string res = getResolutionLabel();
    std::ostringstream ss;
    ss << "PAUSED";
    if (!res.empty()) {
        ss << " • " << res;
    }
    if (m_fps > 0.0) {
        ss << " @ " << static_cast<int>(m_fps + 0.5) << " FPS";
    }
    if (!m_videoFormat.empty()) {
        ss << " • " << m_videoFormat;
    }
    if (m_qualityPreset == "auto") {
        std::string shortR = getShortResolution();
        if (!shortR.empty()) {
            ss << " • Auto (" << shortR << ")";
        } else {
            ss << " • Auto Quality";
        }
    } else {
        ss << " • Quality: " << m_qualityPreset;
    }
    return ss.str();
}

std::string MpvController::getDetailedStatsString() const {
    if (!m_mpv) return "No active media";
    std::ostringstream ss;
    std::string res = getResolutionLabel();
    ss << "VIDEO: " << (res.empty() ? "N/A" : res);
    if (m_fps > 0.0) ss << " @ " << std::fixed << std::setprecision(2) << m_fps << " fps";
    if (!m_videoFormat.empty()) ss << " (" << m_videoFormat << ")";

    char* vcodec = nullptr;
    mpv_get_property(m_mpv, "video-codec", MPV_FORMAT_STRING, &vcodec);
    if (vcodec) {
        ss << "\nV-CODEC: " << vcodec;
        mpv_free(vcodec);
    }

    double vBitrate = 0.0;
    if (mpv_get_property(m_mpv, "video-bitrate", MPV_FORMAT_DOUBLE, &vBitrate) >= 0 && vBitrate > 0) {
        ss << " • " << static_cast<int>(vBitrate / 1000.0) << " kbps";
    }

    char* acodec = nullptr;
    mpv_get_property(m_mpv, "audio-codec-name", MPV_FORMAT_STRING, &acodec);
    if (acodec) {
        ss << "\nAUDIO: " << acodec;
        mpv_free(acodec);
    }
    int64_t sr = 0;
    if (mpv_get_property(m_mpv, "audio-params/samplerate", MPV_FORMAT_INT64, &sr) >= 0 && sr > 0) {
        ss << " • " << sr << " Hz";
    }

    int64_t drops = 0;
    if (mpv_get_property(m_mpv, "frame-drop-count", MPV_FORMAT_INT64, &drops) >= 0) {
        ss << "\nDROPPED FRAMES: " << drops << " • SPEED: " << std::fixed << std::setprecision(2) << m_speed << "x";
    }
    return ss.str();
}

void MpvController::processMpvEvents() {
    if (!m_mpv) return;

    while (true) {
        mpv_event* event = mpv_wait_event(m_mpv, 0);
        if (!event || event->event_id == MPV_EVENT_NONE) {
            break;
        }

        switch (event->event_id) {
            case MPV_EVENT_START_FILE:
                m_lastYtdlError.clear();
                if (m_callbacks.onLoadingStarted) {
                    m_callbacks.onLoadingStarted();
                }
                break;

            case MPV_EVENT_END_FILE: {
                auto* end_file = static_cast<mpv_event_end_file*>(event->data);
                if (end_file && end_file->reason == MPV_END_FILE_REASON_ERROR) {
                    std::string err = "Playback failed: ";
                    err += mpv_error_string(end_file->error);
                    if (!m_lastYtdlError.empty()) {
                        err += "\n\nDetails: " + m_lastYtdlError;
                    }
                    if (m_callbacks.onPlaybackError) {
                        m_callbacks.onPlaybackError(err);
                    }
                } else if (end_file && end_file->reason == MPV_END_FILE_REASON_EOF) {
                    if (m_callbacks.onTrackEnded) {
                        m_callbacks.onTrackEnded();
                    }
                }
                break;
            }

            case MPV_EVENT_COMMAND_REPLY: {
                if (event->error < 0) {
                    std::cerr << "[mpv command reply] error: " << mpv_error_string(event->error) << std::endl;
                }
                break;
            }

            case MPV_EVENT_LOG_MESSAGE: {
                auto* msg = static_cast<mpv_event_log_message*>(event->data);
                if (msg) {
                    std::string text = msg->text ? msg->text : "";
                    if (msg->prefix && (strcmp(msg->prefix, "ytdl_hook") == 0 || msg->log_level <= MPV_LOG_LEVEL_WARN)) {
                        if (!text.empty() && text.find("Starting screenshot") == std::string::npos) {
                            m_lastYtdlError = text;
                        }
                    }
                }
                break;
            }

            case MPV_EVENT_PROPERTY_CHANGE: {
                auto* prop = static_cast<mpv_event_property*>(event->data);
                if (!prop || !prop->data) break;

                if (strcmp(prop->name, "time-pos") == 0) {
                    m_position = *static_cast<double*>(prop->data);
                    if (m_callbacks.onPositionChanged) {
                        m_callbacks.onPositionChanged(m_position);
                    }
                } else if (strcmp(prop->name, "duration") == 0) {
                    m_duration = *static_cast<double*>(prop->data);
                    if (m_callbacks.onDurationChanged) {
                        m_callbacks.onDurationChanged(m_duration);
                    }
                } else if (strcmp(prop->name, "pause") == 0) {
                    bool newPaused = (*static_cast<int*>(prop->data) != 0);
                    if (m_paused != newPaused) {
                        m_paused = newPaused;
                        if (m_callbacks.onPlaybackState) {
                            m_callbacks.onPlaybackState(!m_paused);
                        }
                    }
                } else if (strcmp(prop->name, "volume") == 0) {
                    m_volume = *static_cast<double*>(prop->data);
                    if (m_callbacks.onVolumeChanged) {
                        m_callbacks.onVolumeChanged(m_volume);
                    }
                } else if (strcmp(prop->name, "speed") == 0) {
                    m_speed = *static_cast<double*>(prop->data);
                    if (m_callbacks.onSpeedChanged) {
                        m_callbacks.onSpeedChanged(m_speed);
                    }
                } else if (strcmp(prop->name, "media-title") == 0) {
                    const char* title = *static_cast<const char**>(prop->data);
                    if (title && m_callbacks.onFileLoaded) {
                        m_callbacks.onFileLoaded(title);
                    }
                } else if (strcmp(prop->name, "dwidth") == 0) {
                    m_videoWidth = *static_cast<int64_t*>(prop->data);
                    if (m_callbacks.onResolutionChanged) {
                        m_callbacks.onResolutionChanged(m_videoWidth, m_videoHeight);
                    }
                } else if (strcmp(prop->name, "dheight") == 0) {
                    m_videoHeight = *static_cast<int64_t*>(prop->data);
                    if (m_callbacks.onResolutionChanged) {
                        m_callbacks.onResolutionChanged(m_videoWidth, m_videoHeight);
                    }
                } else if (strcmp(prop->name, "video-format") == 0) {
                    const char* fmt = *static_cast<const char**>(prop->data);
                    m_videoFormat = fmt ? fmt : "";
                } else if (strcmp(prop->name, "estimated-vf-fps") == 0) {
                    m_fps = *static_cast<double*>(prop->data);
                }
                break;
            }

            default:
                break;
        }
    }
}
