@echo off
setlocal
pushd "%~dp0.."

echo ===================================================
echo Building Hyler (Ultra-Optimized Win32)
echo ===================================================

call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 (
    echo [ERROR] Failed to initialize Visual Studio build environment.
    popd
    exit /b 1
)

"C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" -B build-ninja -S . -G Ninja -DCMAKE_MAKE_PROGRAM="C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER_WORKS=1 -DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded
if errorlevel 1 (
    echo [ERROR] CMake configuration failed.
    popd
    exit /b 1
)

"C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" --build build-ninja --config Release
if errorlevel 1 (
    echo [ERROR] Build failed.
    popd
    exit /b 1
)

:: Sync into bin/ distribution directory
if not exist "bin" mkdir bin
copy /y "build-ninja\Hyler.exe" "bin\Hyler.exe" >nul 2>nul
if errorlevel 1 (
    del /f /q "bin\Hyler.exe.old" >nul 2>nul
    move /y "bin\Hyler.exe" "bin\Hyler.exe.old" >nul 2>nul
    copy /y "build-ninja\Hyler.exe" "bin\Hyler.exe" >nul
)
:: Keep NativeVideoPlayer.exe copy in sync for any legacy shortcuts
copy /y "build-ninja\Hyler.exe" "bin\NativeVideoPlayer.exe" >nul 2>nul
if errorlevel 1 (
    del /f /q "bin\NativeVideoPlayer.exe.old" >nul 2>nul
    move /y "bin\NativeVideoPlayer.exe" "bin\NativeVideoPlayer.exe.old" >nul 2>nul
    copy /y "build-ninja\Hyler.exe" "bin\NativeVideoPlayer.exe" >nul 2>nul
)
copy /y "build-ninja\mpv.dll" "bin\mpv.dll" >nul
if exist "build-ninja\yt-dlp.exe" copy /y "build-ninja\yt-dlp.exe" "bin\yt-dlp.exe" >nul
if exist "build-ninja\yt-dlp.conf" copy /y "build-ninja\yt-dlp.conf" "bin\yt-dlp.conf" >nul

echo.
echo [SUCCESS] Optimized build ready in bin\Hyler.exe
popd
