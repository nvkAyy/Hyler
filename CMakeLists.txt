cmake_minimum_required(VERSION 3.20)
project(Hyler LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT Embedded)
    add_compile_options(
        /EHsc 
        /utf-8 
        /O2          # Maximize speed
        /Oi          # Enable intrinsic functions
        /Ot          # Favor fast code
        /Oy          # Frame pointer omission
        /GL          # Whole program optimization
        /Gy          # Function-level linking (strip unused code)
        /Gw          # Global data optimization
        /GF          # String pooling
        /fp:fast     # Fast floating point math model
        /permissive- # Standard conformance
        /Zc:inline   # Remove unreferenced inline functions
    )
    add_link_options(
        /LTCG        # Link-time code generation
        /OPT:REF     # Eliminate unreferenced functions and data
        /OPT:ICF     # Fold identical functions and constants
    )
    add_definitions(-DUNICODE -D_UNICODE -DNDEBUG)
endif()

set(MPV_DEV_DIR "${CMAKE_SOURCE_DIR}/third_party/mpv-dev")
set(MPV_INCLUDE_DIR "${MPV_DEV_DIR}/include")
set(MPV_LIBRARY "${MPV_DEV_DIR}/mpv.lib")

add_executable(Hyler WIN32
    # Resources (App icon and modern manifest)
    "${CMAKE_SOURCE_DIR}/resources/app.rc"
    "${CMAKE_SOURCE_DIR}/resources/app.manifest"

    # Headers
    include/core/MpvController.hpp
    include/core/PlaylistModel.hpp
    include/core/SettingsManager.hpp
    include/ui/ControlBar.hpp
    include/ui/EqualizerDialog.hpp
    include/ui/MainWindow.hpp
    include/ui/MainWindowHelpers.hpp
    include/ui/PlaylistSidebar.hpp
    include/ui/VideoWidget.hpp
    include/ui/OsdOverlay.hpp
    include/ui/Theme.hpp

    # Source files
    src/main.cpp
    src/core/MpvController.cpp
    src/core/PlayListModel.cpp
    src/core/SettingsManager.cpp
    src/ui/Theme.cpp
    src/ui/ControlBar.cpp
    src/ui/EqualizerDialog.cpp
    src/ui/MainWindow.cpp
    src/ui/MainWindowDialogs.cpp
    src/ui/PlaylistSidebar.cpp
    src/ui/VideoWidget.cpp
    src/ui/OsdOverlay.cpp
)

target_include_directories(Hyler PRIVATE 
    ${CMAKE_CURRENT_SOURCE_DIR}/include 
    ${MPV_INCLUDE_DIR}
)

target_link_libraries(Hyler PRIVATE
    ${MPV_LIBRARY}
    user32
    gdi32
    shell32
    comctl32
    comdlg32
    dwmapi
    shlwapi
)

# Ensure bin/ exists and copy runtime dependencies to build dir and bin/
add_custom_command(TARGET Hyler POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_SOURCE_DIR}/bin"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${MPV_DEV_DIR}/libmpv-2.dll"
        "$<TARGET_FILE_DIR:Hyler>/mpv.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${MPV_DEV_DIR}/libmpv-2.dll"
        "${CMAKE_SOURCE_DIR}/bin/mpv.dll"
)

# Automatically copy yt-dlp next to executable and into bin/ if present
if(EXISTS "${MPV_DEV_DIR}/yt-dlp.exe")
    add_custom_command(TARGET Hyler POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${MPV_DEV_DIR}/yt-dlp.exe"
            "$<TARGET_FILE_DIR:Hyler>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${MPV_DEV_DIR}/yt-dlp.exe"
            "${CMAKE_SOURCE_DIR}/bin"
    )
endif()

if(EXISTS "${MPV_DEV_DIR}/yt-dlp.conf")
    add_custom_command(TARGET Hyler POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${MPV_DEV_DIR}/yt-dlp.conf"
            "$<TARGET_FILE_DIR:Hyler>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${MPV_DEV_DIR}/yt-dlp.conf"
            "${CMAKE_SOURCE_DIR}/bin"
    )
endif()
