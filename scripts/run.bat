@echo off
setlocal
set "ROOT_DIR=%~dp0.."
if exist "%ROOT_DIR%\bin\Hyler.exe" (
    start "" /D "%ROOT_DIR%\bin" "%ROOT_DIR%\bin\Hyler.exe" %*
) else (
    start "" /D "%ROOT_DIR%\bin" "%ROOT_DIR%\bin\NativeVideoPlayer.exe" %*
)
