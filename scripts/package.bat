@echo off
setlocal
pushd "%~dp0.."

echo ===================================================
echo Packaging Hyler into Single Downloadable EXE
echo ===================================================

if not exist "bin\Hyler.exe" (
    echo [INFO] bin\Hyler.exe not found. Building first...
    call scripts\build.bat
    if errorlevel 1 (
        popd
        exit /b 1
    )
)

call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 (
    echo [ERROR] Failed to initialize Visual Studio build environment.
    popd
    exit /b 1
)

if not exist "dist" mkdir dist
if exist "dist\hyler.sed" del /f /q "dist\hyler.sed" >nul 2>nul

rc.exe /nologo /fo "dist\portable.res" "scripts\portable.rc"
if errorlevel 1 (
    echo [ERROR] Resource compilation failed.
    popd
    exit /b 1
)

cl.exe /nologo /O2 /EHsc /std:c++20 /DUNICODE /D_UNICODE /Fe:"dist\Hyler-Portable.exe" "scripts\portable_stub.cpp" "dist\portable.res" /link /SUBSYSTEM:WINDOWS user32.lib shell32.lib
if errorlevel 1 (
    echo [ERROR] Portable EXE linking failed.
    popd
    exit /b 1
)

del /f /q "dist\portable.res" "portable_stub.obj" >nul 2>nul

echo.
echo [SUCCESS] Downloadable standalone executable ready: dist\Hyler-Portable.exe
popd
