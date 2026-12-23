cmake_minimum_required(VERSION 3.24)

project(JonakiPlayer
    VERSION 0.1.5
    DESCRIPTION "Autonomous Cross-Platform PotPlayer Reimplementation"
    LANGUAGES C CXX
)

# Git commit detection for versioning
execute_process(
    COMMAND git rev-parse --short HEAD
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    OUTPUT_VARIABLE JONAKI_GIT_COMMIT
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)
if(NOT JONAKI_GIT_COMMIT)
    set(JONAKI_GIT_COMMIT "unknown")
endif()

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/src/core/Version.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/core/Version.h
    @ONLY
)

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/packaging/linux/org.jonakiplayer.JonakiPlayer.metainfo.xml.in
    ${CMAKE_CURRENT_BINARY_DIR}/packaging/linux/org.jonakiplayer.JonakiPlayer.metainfo.xml
    @ONLY
)

include(GNUInstallDirs)

# Linux RPATH Hygiene: Prevent build-tree RPATH leakage in installed artifacts
if(UNIX AND NOT APPLE)
    set(CMAKE_SKIP_BUILD_RPATH FALSE)
    set(CMAKE_BUILD_WITH_INSTALL_RPATH FALSE)
    set(CMAKE_INSTALL_RPATH "")
    set(CMAKE_INSTALL_RPATH_USE_LINK_PATH FALSE)
endif()

# Enforce C++20 standard
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Qt 6 Configuration
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS
    Core
    Gui
    Widgets
    Network
    OpenGL
    OpenGLWidgets
)
if(UNIX AND NOT APPLE)
    find_package(Qt6 QUIET COMPONENTS DBus)
endif()

# Multi-threading library
find_package(Threads REQUIRED)

# PkgConfig & libmpv
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(MPV QUIET mpv)
    pkg_check_modules(SQLITE3 QUIET sqlite3)
    pkg_check_modules(FFMPEG QUIET libavformat libavcodec libavutil libswscale)
endif()

if(NOT FFMPEG_FOUND)
    find_path(FFMPEG_INCLUDE_DIRS NAMES libavformat/avformat.h)
    find_library(AVFORMAT_LIBRARY NAMES avformat)
    find_library(AVCODEC_LIBRARY NAMES avcodec)
    find_library(AVUTIL_LIBRARY NAMES avutil)
    find_library(SWSCALE_LIBRARY NAMES swscale)
    if(FFMPEG_INCLUDE_DIRS AND AVFORMAT_LIBRARY AND AVCODEC_LIBRARY AND AVUTIL_LIBRARY AND SWSCALE_LIBRARY)
        set(FFMPEG_FOUND TRUE)
        set(FFMPEG_LIBRARIES ${AVFORMAT_LIBRARY} ${AVCODEC_LIBRARY} ${AVUTIL_LIBRARY} ${SWSCALE_LIBRARY})
    endif()
endif()

if(NOT SQLITE3_FOUND)
    find_path(SQLITE3_INCLUDE_DIRS NAMES sqlite3.h)
    find_library(SQLITE3_LIBRARIES NAMES sqlite3)
endif()

if(NOT SQLITE3_LIBRARIES)
    set(SQLITE3_LIBRARIES sqlite3)
endif()

if(NOT MPV_FOUND)
    find_path(MPV_INCLUDE_DIRS NAMES mpv/client.h)
    find_library(MPV_LIBRARIES NAMES mpv)
    if(MPV_INCLUDE_DIRS AND MPV_LIBRARIES)
        set(MPV_FOUND TRUE)
    endif()
endif()

if(MPV_FOUND)
    message(STATUS "Found libmpv: ${MPV_LIBRARIES}")
else()
    message(FATAL_ERROR "libmpv required for Milestone M2 playback engine!")
endif()

find_package(ZLIB REQUIRED)

# Compiler warnings and optimization flags
if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Sanitizer Build Configurations (Milestone M9 Wave 9.1)
option(ENABLE_UBSAN "Enable UndefinedBehaviorSanitizer (-fsanitize=undefined)" OFF)
option(ENABLE_ASAN "Enable AddressSanitizer and LeakSanitizer (-fsanitize=address)" OFF)
option(ENABLE_TSAN "Enable ThreadSanitizer (-fsanitize=thread)" OFF)
option(ENABLE_WIN32_HEAP_CHECK "Enable Win32 Heap Diagnostics on Windows" OFF)

if(ENABLE_TSAN AND (ENABLE_ASAN OR ENABLE_UBSAN))
    message(FATAL_ERROR "ThreadSanitizer (TSan) cannot be combined with AddressSanitizer (ASan) or UndefinedBehaviorSanitizer (UBSan)!")
endif()

if(ENABLE_UBSAN)
    if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        message(FATAL_ERROR "UBSan (-fsanitize=undefined) is not supported on Windows MinGW/UCRT GCC toolchains (missing libubsan runtime). UBSan is enabled on Linux GCC/Clang.")
    elseif(MSVC)
        message(WARNING "UBSan is not supported on MSVC cl.exe")
    else()
        add_compile_options(-fsanitize=undefined -fno-omit-frame-pointer)
        add_link_options(-fsanitize=undefined)
        message(STATUS "Enabled UndefinedBehaviorSanitizer (UBSan)")
    endif()
endif()

if(ENABLE_ASAN)
    if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        message(FATAL_ERROR "ASan (-fsanitize=address) is not supported on Windows MinGW/UCRT GCC toolchains (missing libasan runtime). ASan is enabled on Linux GCC/Clang and MSVC.")
    elseif(MSVC)
        add_compile_options(/fsanitize=address)
        message(STATUS "Enabled AddressSanitizer (MSVC ASan)")
    else()
        add_compile_options(-fsanitize=address -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address)
        message(STATUS "Enabled AddressSanitizer (GCC/Clang ASan)")
    endif()
endif()

if(ENABLE_TSAN)
    if(WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        message(FATAL_ERROR "TSan (-fsanitize=thread) is not supported on Windows MinGW/UCRT GCC toolchains. TSan is dedicated to Linux CI (Ubuntu/Debian).")
    else()
        add_compile_options(-fsanitize=thread -fno-omit-frame-pointer)
        add_link_options(-fsanitize=thread)
        message(STATUS "Enabled ThreadSanitizer (TSan)")
    endif()
endif()

if(ENABLE_WIN32_HEAP_CHECK AND WIN32)
    add_compile_definitions(ENABLE_WIN32_HEAP_CHECK=1)
    message(STATUS "Enabled Win32 Heap Diagnostics")
endif()

# Include directories
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_BINARY_DIR}/generated
    ${MPV_INCLUDE_DIRS}
)

# Source file definitions
set(CORE_SOURCES
    src/core/Logger.cpp
    src/core/Logger.h
    src/core/Constants.h
    src/core/EventBus.h
    src/core/AppPaths.cpp
    src/core/AppPaths.h
)

set(PLATFORM_SOURCES
    src/platform/PlatformScreensaver.cpp
    src/platform/PlatformScreensaver.h
    src/platform/PlatformWindowHelper.cpp
    src/platform/PlatformWindowHelper.h
    src/platform/PlatformSystemInfo.cpp
    src/platform/PlatformSystemInfo.h
    src/platform/MprisController.cpp
    src/platform/MprisController.h
)

set(SETTINGS_SOURCES
    src/settings/SettingsManager.cpp
    src/settings/SettingsManager.h
    src/settings/SettingsTransaction.cpp
    src/settings/SettingsTransaction.h
)

set(INPUT_SOURCES
    src/input/ActionManager.cpp
    src/input/ActionManager.h
)

set(PLAYBACK_SOURCES
    src/playback/IPlaybackEngine.h
    src/playback/MpvPlaybackEngine.cpp
    src/playback/MpvPlaybackEngine.h
)

set(VIDEO_SOURCES
    src/video/VideoOpenGLWidget.cpp
    src/video/VideoOpenGLWidget.h
    src/video/ThumbnailExtractor.cpp
    src/video/ThumbnailExtractor.h
)

set(PLAYLIST_SOURCES
    src/playlist/DplPlaylistParser.cpp
    src/playlist/DplPlaylistParser.h
    src/playlist/ResumeStore.cpp
    src/playlist/ResumeStore.h
    src/playlist/PlaylistModel.cpp
    src/playlist/PlaylistModel.h
    src/playlist/PlaylistController.cpp
    src/playlist/PlaylistController.h
    src/playlist/BookmarkManager.cpp
    src/playlist/BookmarkManager.h
)

set(SUBTITLE_SOURCES
    src/subtitles/SubtitleManager.cpp
    src/subtitles/SubtitleManager.h
)

set(NETWORK_SOURCES
    src/network/UrlValidator.cpp
    src/network/UrlValidator.h
)

set(UI_SOURCES
    src/ui/MainWindow.cpp
    src/ui/MainWindow.h
    src/ui/SkinRenderer.cpp
    src/ui/SkinRenderer.h
    src/ui/SkinParser.cpp
    src/ui/SkinParser.h
    src/ui/PaletteSampler.cpp
    src/ui/PaletteSampler.h
    src/ui/DsfArchiveExtractor.cpp
    src/ui/DsfArchiveExtractor.h
    src/ui/PotPlayerSkinCompiler.cpp
    src/ui/PotPlayerSkinCompiler.h
    src/ui/SkinThemeModel.h
    src/ui/NinePatchRenderer.cpp
    src/ui/NinePatchRenderer.h
    src/ui/PlayPauseOverlayWidget.cpp
    src/ui/PlayPauseOverlayWidget.h
    src/ui/FramelessWindowHelper.cpp
    src/ui/FramelessWindowHelper.h
    src/ui/TitleBarWidget.cpp
    src/ui/TitleBarWidget.h
    src/ui/BottomControlBar.cpp
    src/ui/BottomControlBar.h
    src/ui/SkinButton.cpp
    src/ui/SkinButton.h
    src/ui/PlaylistDrawer.cpp
    src/ui/PlaylistDrawer.h
    src/ui/ContextMenuBuilder.cpp
    src/ui/ContextMenuBuilder.h
    src/ui/FrameCaptureHelper.cpp
    src/ui/FrameCaptureHelper.h
    src/ui/OpenUrlDialog.cpp
    src/ui/OpenUrlDialog.h
    src/ui/JumpToTimeDialog.cpp
    src/ui/JumpToTimeDialog.h
    src/ui/MediaInfoDialog.cpp
    src/ui/MediaInfoDialog.h
    src/ui/FilterManagerDialog.cpp
    src/ui/FilterManagerDialog.h
    src/ui/SubtitleBrowserDialog.cpp
    src/ui/SubtitleBrowserDialog.h
    src/ui/ExtendCropDialog.cpp
    src/ui/ExtendCropDialog.h
    src/ui/ShaderStackDialog.cpp
    src/ui/ShaderStackDialog.h
    src/ui/ChapterBookmarkDialog.cpp
    src/ui/ChapterBookmarkDialog.h
    src/ui/SceneBrowserDialog.cpp
    src/ui/SceneBrowserDialog.h
    src/ui/AbRepeatListDialog.cpp
    src/ui/AbRepeatListDialog.h
    src/ui/FileNavigatorDialog.cpp
    src/ui/FileNavigatorDialog.h
    src/ui/ControlBoxDialog.cpp
    src/ui/ControlBoxDialog.h
    src/ui/PreferencesDialog.cpp
    src/ui/PreferencesDialog.h
    src/ui/preferences/PreferencesPageBase.cpp
    src/ui/preferences/PreferencesPageBase.h
    src/ui/preferences/GeneralPreferencesPage.cpp
    src/ui/preferences/GeneralPreferencesPage.h
    src/ui/preferences/PlaybackPreferencesPage.cpp
    src/ui/preferences/PlaybackPreferencesPage.h
    src/ui/preferences/VideoPreferencesPage.cpp
    src/ui/preferences/VideoPreferencesPage.h
    src/ui/preferences/AudioPreferencesPage.cpp
    src/ui/preferences/AudioPreferencesPage.h
    src/ui/preferences/SubtitlePreferencesPage.cpp
    src/ui/preferences/SubtitlePreferencesPage.h
    src/ui/preferences/FilterControlPreferencesPage.cpp
    src/ui/preferences/FilterControlPreferencesPage.h
)

set(THEME_SOURCES
    src/theme/ThemeManifest.cpp
    src/theme/ThemeManifest.h
    src/theme/NativeThemeLoader.cpp
    src/theme/NativeThemeLoader.h
    src/theme/ThemeManager.cpp
    src/theme/ThemeManager.h
)

set(APP_SOURCES
    src/application/main.cpp
    src/application/JonakiApplication.cpp
    src/application/JonakiApplication.h
    src/application/SingleInstanceGuard.cpp
    src/application/SingleInstanceGuard.h
)

set(RESOURCE_SOURCES
    resources/resources.qrc
)

if(WIN32)
    configure_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/jonaki.rc.in
        ${CMAKE_CURRENT_BINARY_DIR}/generated/resources/jonaki.rc
        @ONLY
    )
    list(APPEND RESOURCE_SOURCES ${CMAKE_CURRENT_BINARY_DIR}/generated/resources/jonaki.rc)
endif()

# Main Executable
add_executable(JonakiPlayer
    ${APP_SOURCES}
    ${CORE_SOURCES}
    ${PLATFORM_SOURCES}
    ${SETTINGS_SOURCES}
    ${INPUT_SOURCES}
    ${NETWORK_SOURCES}
    ${PLAYBACK_SOURCES}
    ${PLAYLIST_SOURCES}
    ${SUBTITLE_SOURCES}
    ${VIDEO_SOURCES}
    ${UI_SOURCES}
    ${THEME_SOURCES}
    ${RESOURCE_SOURCES}
)

target_link_libraries(JonakiPlayer PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
    Qt6::OpenGL
    Qt6::OpenGLWidgets
    ${MPV_LIBRARIES}
    ${SQLITE3_LIBRARIES}
    ZLIB::ZLIB
)

target_compile_definitions(JonakiPlayer PRIVATE HAVE_MPV=1)
if(FFMPEG_FOUND)
    target_include_directories(JonakiPlayer PRIVATE ${FFMPEG_INCLUDE_DIRS})
    target_link_libraries(JonakiPlayer PRIVATE ${FFMPEG_LIBRARIES})
    target_compile_definitions(JonakiPlayer PRIVATE HAVE_FFMPEG=1)
    message(STATUS "Found FFmpeg libraries for ThumbnailExtractor")
endif()

# Platform specific configurations
if(WIN32)
    set_target_properties(JonakiPlayer PROPERTIES WIN32_EXECUTABLE TRUE)
    target_compile_definitions(JonakiPlayer PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(JonakiPlayer PRIVATE dwmapi shell32 user32 opengl32 psapi)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(JonakiPlayer PRIVATE Threads::Threads GL)
    if(Qt6DBus_FOUND)
        target_link_libraries(JonakiPlayer PRIVATE Qt6::DBus)
        target_compile_definitions(JonakiPlayer PRIVATE HAVE_QT_DBUS=1)
    endif()
endif()

# Copy native clean-room themes and GLSL shaders into build directory for local execution and testing
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/resources/themes/ DESTINATION ${CMAKE_CURRENT_BINARY_DIR}/themes)
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/resources/shaders/ DESTINATION ${CMAKE_CURRENT_BINARY_DIR}/shaders)

# Enable Testing
enable_testing()
add_subdirectory(tests)

# Installation Rules & Clean-Room Packaging Manifest
# Explicitly packages only the compiled application and independently authored native assets.
# Strictly excludes all reference spritesheets, proprietary skin dumps, and test media (TDR-011).
install(TARGETS JonakiPlayer RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY resources/skins/ DESTINATION ${CMAKE_INSTALL_DATADIR}/jonaki/skins
        PATTERN "reference" EXCLUDE
        PATTERN "*.dsf" EXCLUDE
        PATTERN "*.bmp" EXCLUDE
        PATTERN "Main.png" EXCLUDE
)
install(DIRECTORY resources/themes/ DESTINATION ${CMAKE_INSTALL_DATADIR}/jonaki/themes)
install(DIRECTORY resources/shaders/ DESTINATION ${CMAKE_INSTALL_DATADIR}/jonaki/shaders)
install(FILES LICENSE packaging/THIRD_PARTY_NOTICES.txt DESTINATION ${CMAKE_INSTALL_DOCDIR})

if(UNIX AND NOT APPLE)
    # Freedesktop Hicolor Multi-Size Icons
    foreach(ICON_SIZE 16 32 48 64 128 256 512)
        install(FILES packaging/linux/icons/hicolor/${ICON_SIZE}x${ICON_SIZE}/apps/org.jonakiplayer.JonakiPlayer.png
                DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${ICON_SIZE}x${ICON_SIZE}/apps)
    endforeach()

    # Legacy Pixmaps fallback icon
    install(FILES packaging/linux/icons/hicolor/256x256/apps/org.jonakiplayer.JonakiPlayer.png
            DESTINATION ${CMAKE_INSTALL_DATADIR}/pixmaps
            RENAME org.jonakiplayer.JonakiPlayer.png)

    # Desktop Entry Specification
    install(FILES packaging/linux/org.jonakiplayer.JonakiPlayer.desktop
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)

    # AppStream Metadata Specification
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/packaging/linux/org.jonakiplayer.JonakiPlayer.metainfo.xml
            DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
endif()

# CPack Release Packaging Configuration
set(CPACK_PACKAGE_NAME "jonakiplayer")
set(CPACK_PACKAGE_VENDOR "JonakiPlayer")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Autonomous Cross-Platform PotPlayer Reimplementation")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")

if(UNIX AND NOT APPLE)
    set(CPACK_GENERATOR "DEB")
    set(CPACK_DEBIAN_PACKAGE_NAME "jonakiplayer")
    set(CPACK_DEBIAN_FILE_NAME "DEB-DEFAULT")
    set(CPACK_DEBIAN_PACKAGE_SECTION "video")
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "JonakiPlayer Maintainers <maintainers@jonakiplayer.org>")
    set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/jonakisoft/JonakiPlayer")
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "qt6-wayland, pipewire-pulse | pulseaudio")
    set(CPACK_DEBIAN_PACKAGE_CONTROL_STRICT_PERMISSION TRUE)
    set(CPACK_STRIP_FILES TRUE)
endif()

include(CPack)
