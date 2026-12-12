# Hyler

A lightweight, hardware-accelerated desktop video player for Windows built with **C++20**, **native Win32**, and **libmpv** (with `yt-dlp` stream support).

## Download

Download the latest release from [GitHub Releases (v1.0.0)](https://github.com/nvkAyy/Hyler/releases/tag/v1.0.0):

- **Portable ZIP** (recommended): [Hyler-v1.0.0-win64.zip](https://github.com/nvkAyy/Hyler/releases/download/v1.0.0/Hyler-v1.0.0-win64.zip)
  1. Extract the `.zip` to any folder.
  2. Double-click `Hyler.exe` to launch.
- **Standalone EXE**: [Hyler-Portable.exe](https://github.com/nvkAyy/Hyler/releases/download/v1.0.0/Hyler-Portable.exe)
  - Double-click directly (extracts runtime dependencies to `%LOCALAPPDATA%\Hyler\app\` on first run).

## Features
- Pure Win32 UI with pitch-black & neon-pink styling
- Direct3D 11 (`gpu-context=d3d11`) hardware-accelerated playback via `libmpv`
- Local file and YouTube/stream URL playback with quality presets (Lowest up to 4K/Auto)
- Persistent recent file and stream title history
- 10-band audio equalizer, subtitle/speed cycling, and instant screenshot capture

## Project Structure
- `include/` & `src/` — C++20 core (`MpvController`, `SettingsManager`) and Win32 UI (`MainWindow`, `ControlBar`, `VideoWidget`, `OsdOverlay`, `EqualizerDialog`)
- `resources/` — Windows application manifest (`app.manifest`) and resource script (`app.rc`)
- `assets/` — Application icons
- `third_party/mpv-dev/` — `libmpv` headers, import library, and runtime DLL (`yt-dlp.exe` if bundled)
- `scripts/` — Build (`build.bat`) and launch (`run.bat`) scripts
- `bin/` — Compiled executable and runtime dependencies (generated on build)

## Prerequisites (Windows)
- Visual Studio 2022/2026 Build Tools (MSVC x64, CMake, and Ninja)
- `third_party/mpv-dev/` containing `include/`, `mpv.lib`, and `libmpv-2.dll` (and optionally `yt-dlp.exe`)

## Build & Run

### Using the helper scripts (from project root or `scripts/`)
```bat
scripts\build.bat
scripts\run.bat
```

### Manual CMake + Ninja (from an x64 Native Tools Command Prompt)
```bat
cmake -B build-ninja -S . -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-ninja --config Release
```

The compiled binary and runtime dependencies (`mpv.dll`, `yt-dlp.exe`) are output to `bin\Hyler.exe`.
