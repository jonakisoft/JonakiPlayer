# Tests CMakeLists.txt

find_package(Qt6 REQUIRED COMPONENTS Test Core)
find_package(Threads REQUIRED)

add_compile_definitions(JONAKI_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
set(JONAKI_TEST_QPA_PLATFORM "offscreen" CACHE STRING "Default QT_QPA_PLATFORM for CTest")

# 1. Settings Unit Tests
add_executable(SettingsTest
    unit/test_settings.cpp
    ../src/settings/SettingsManager.cpp
    ../src/settings/SettingsTransaction.cpp
    ../src/core/Logger.cpp
)

target_link_libraries(SettingsTest PRIVATE
    Qt6::Core
    Qt6::Test
)

add_test(NAME SettingsTest COMMAND SettingsTest)

# 2. Mock Playback Engine Unit Tests
add_executable(PlaybackEngineMockTest
    unit/test_playback_mock.cpp
    ../src/core/Logger.cpp
)

target_link_libraries(PlaybackEngineMockTest PRIVATE
    Qt6::Core
    Qt6::Test
)

add_test(NAME PlaybackEngineMockTest COMMAND PlaybackEngineMockTest)

# 3. Real libmpv Integration Tests
add_executable(MpvPlaybackIntegrationTest
    integration/test_mpv_integration.cpp
    ../src/playback/MpvPlaybackEngine.cpp
    ../src/platform/PlatformScreensaver.cpp
    ../src/network/UrlValidator.cpp
    ../src/core/Logger.cpp
)

target_link_libraries(MpvPlaybackIntegrationTest PRIVATE
    Qt6::Core
    Qt6::Test
    ${MPV_LIBRARIES}
)

target_compile_definitions(MpvPlaybackIntegrationTest PRIVATE HAVE_MPV=1)

if(WIN32)
    target_compile_definitions(MpvPlaybackIntegrationTest PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(MpvPlaybackIntegrationTest PRIVATE dwmapi shell32 user32)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(MpvPlaybackIntegrationTest PRIVATE Threads::Threads GL)
endif()

add_test(NAME MpvPlaybackIntegrationTest COMMAND MpvPlaybackIntegrationTest)

# 4. Skin Parser Unit Tests
add_executable(SkinParserTest
    unit/test_skin_parser.cpp
    ../src/ui/SkinParser.cpp
    ../src/core/Logger.cpp
)

target_link_libraries(SkinParserTest PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
)

add_test(NAME SkinParserTest COMMAND SkinParserTest)

# 5. Playlist & Resume Store Unit Tests
add_executable(PlaylistTest
    unit/test_playlist.cpp
    ../src/playlist/DplPlaylistParser.cpp
    ../src/playlist/ResumeStore.cpp
    ../src/playlist/PlaylistModel.cpp
    ../src/playlist/PlaylistController.cpp
    ../src/settings/SettingsManager.cpp
    ../src/network/UrlValidator.cpp
    ../src/core/Logger.cpp
)

target_link_libraries(PlaylistTest PRIVATE
    Qt6::Core
    Qt6::Test
    ${SQLITE3_LIBRARIES}
)

add_test(NAME PlaylistTest COMMAND PlaylistTest)

# 6. Subtitles & OSD Unit Tests
add_executable(SubtitleTest
    unit/test_subtitles.cpp
    ../src/subtitles/SubtitleManager.cpp
    ../src/settings/SettingsManager.cpp
    ../src/playback/MpvPlaybackEngine.cpp
    ../src/platform/PlatformScreensaver.cpp
    ../src/network/UrlValidator.cpp
    ../src/core/Logger.cpp
)

target_link_libraries(SubtitleTest PRIVATE
    Qt6::Core
    Qt6::Test
    ${MPV_LIBRARIES}
)

target_compile_definitions(SubtitleTest PRIVATE HAVE_MPV=1)

if(WIN32)
    target_compile_definitions(SubtitleTest PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(SubtitleTest PRIVATE dwmapi shell32 user32)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(SubtitleTest PRIVATE Threads::Threads GL)
endif()

add_test(NAME SubtitleTest COMMAND SubtitleTest)

# 7. Audio & Video Filters Unit/Integration Tests
add_executable(AudioVideoFilterTest
    unit/test_audio_video_filters.cpp
    ../src/playback/MpvPlaybackEngine.cpp
    ../src/platform/PlatformScreensaver.cpp
    ../src/network/UrlValidator.cpp
    ../src/settings/SettingsManager.cpp
    ../src/core/Logger.cpp
)

target_link_libraries(AudioVideoFilterTest PRIVATE
    Qt6::Core
    Qt6::Test
    ${MPV_LIBRARIES}
)

target_compile_definitions(AudioVideoFilterTest PRIVATE HAVE_MPV=1)

if(WIN32)
    target_compile_definitions(AudioVideoFilterTest PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(AudioVideoFilterTest PRIVATE dwmapi shell32 user32)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(AudioVideoFilterTest PRIVATE Threads::Threads GL)
endif()

add_test(NAME AudioVideoFilterTest COMMAND AudioVideoFilterTest)

# 9. Preferences Dialog & Settings Transaction Unit Tests
add_executable(PreferencesDialogTest
    unit/test_preferences_dialog.cpp
    ../src/settings/SettingsManager.cpp
    ../src/settings/SettingsTransaction.cpp
    ../src/ui/PreferencesDialog.cpp
    ../src/ui/preferences/PreferencesPageBase.cpp
    ../src/ui/preferences/GeneralPreferencesPage.cpp
    ../src/ui/preferences/PlaybackPreferencesPage.cpp
    ../src/ui/preferences/VideoPreferencesPage.cpp
    ../src/ui/preferences/AudioPreferencesPage.cpp
    ../src/ui/preferences/SubtitlePreferencesPage.cpp
    ../src/ui/preferences/FilterControlPreferencesPage.cpp
    ../src/input/ActionManager.cpp
    ../src/theme/ThemeManifest.cpp
    ../src/theme/NativeThemeLoader.cpp
    ../src/theme/ThemeManager.cpp
    ../src/core/AppPaths.cpp
    ../src/ui/SkinRenderer.cpp
    ../src/ui/NinePatchRenderer.cpp
    ../src/ui/PlayPauseOverlayWidget.cpp
    ../src/ui/PotPlayerSkinCompiler.cpp
    ../src/ui/SkinParser.cpp
    ../src/ui/PaletteSampler.cpp
    ../src/ui/DsfArchiveExtractor.cpp
    ../src/platform/PlatformSystemInfo.cpp
    ../src/core/Logger.cpp
    ../resources/resources.qrc
)

target_link_libraries(PreferencesDialogTest PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Test
    ZLIB::ZLIB
)

if(WIN32)
    target_link_libraries(PreferencesDialogTest PRIVATE psapi)
endif()

add_test(NAME PreferencesDialogTest COMMAND PreferencesDialogTest)

# 10. Frame Capture Subsystem Integration Tests
add_executable(FrameCaptureTest
    integration/test_frame_capture.cpp
    ../src/playback/MpvPlaybackEngine.cpp
    ../src/platform/PlatformScreensaver.cpp
    ../src/network/UrlValidator.cpp
    ../src/ui/FrameCaptureHelper.cpp
    ../src/settings/SettingsManager.cpp
    ../src/core/Logger.cpp
)

target_link_libraries(FrameCaptureTest PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Test
    ${MPV_LIBRARIES}
)

target_compile_definitions(FrameCaptureTest PRIVATE HAVE_MPV=1)

if(WIN32)
    target_compile_definitions(FrameCaptureTest PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(FrameCaptureTest PRIVATE dwmapi shell32 user32)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(FrameCaptureTest PRIVATE Threads::Threads GL)
endif()

add_test(NAME FrameCaptureTest COMMAND FrameCaptureTest)

# 11. Open URL Dialog Unit Tests
add_executable(OpenUrlDialogTest
    unit/test_open_url_dialog.cpp
    ../src/ui/OpenUrlDialog.cpp
    ../src/network/UrlValidator.cpp
    ../src/settings/SettingsManager.cpp
    ../src/theme/ThemeManifest.cpp
    ../src/theme/NativeThemeLoader.cpp
    ../src/theme/ThemeManager.cpp
    ../src/core/AppPaths.cpp
    ../src/ui/SkinRenderer.cpp
    ../src/ui/NinePatchRenderer.cpp
    ../src/ui/PlayPauseOverlayWidget.cpp
    ../src/ui/PotPlayerSkinCompiler.cpp
    ../src/ui/SkinParser.cpp
    ../src/ui/PaletteSampler.cpp
    ../src/ui/DsfArchiveExtractor.cpp
    ../src/core/Logger.cpp
    ../resources/resources.qrc
)

target_link_libraries(OpenUrlDialogTest PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Test
    ZLIB::ZLIB
)

add_test(NAME OpenUrlDialogTest COMMAND OpenUrlDialogTest)

# 12. Network Streaming Integration Tests
add_executable(NetworkStreamingTest
    integration/test_network_streaming.cpp
    ../src/playback/MpvPlaybackEngine.cpp
    ../src/platform/PlatformScreensaver.cpp
    ../src/network/UrlValidator.cpp
    ../src/core/Logger.cpp
)

target_link_libraries(NetworkStreamingTest PRIVATE
    Qt6::Core
    Qt6::Network
    Qt6::Test
    ${MPV_LIBRARIES}
)

target_compile_definitions(NetworkStreamingTest PRIVATE HAVE_MPV=1)

if(WIN32)
    target_compile_definitions(NetworkStreamingTest PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(NetworkStreamingTest PRIVATE dwmapi shell32 user32)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(NetworkStreamingTest PRIVATE Threads::Threads GL)
endif()

add_test(NAME NetworkStreamingTest COMMAND NetworkStreamingTest)

# 13. Hardware-Decoding Profiles Integration Tests
add_executable(HwdecProfileTest
    integration/test_hwdec_profiles.cpp
    ../src/playback/MpvPlaybackEngine.cpp
    ../src/platform/PlatformScreensaver.cpp
    ../src/network/UrlValidator.cpp
    ../src/settings/SettingsManager.cpp
    ../src/core/Logger.cpp
)

target_link_libraries(HwdecProfileTest PRIVATE
    Qt6::Core
    Qt6::Test
    ${MPV_LIBRARIES}
)

target_compile_definitions(HwdecProfileTest PRIVATE HAVE_MPV=1)

if(WIN32)
    target_compile_definitions(HwdecProfileTest PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(HwdecProfileTest PRIVATE dwmapi shell32 user32)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(HwdecProfileTest PRIVATE Threads::Threads GL)
endif()

add_test(NAME HwdecProfileTest COMMAND HwdecProfileTest)

# 14. A-B Repeat Unit Tests
add_executable(ABRepeatTest
    unit/test_ab_repeat.cpp
    ../src/playback/MpvPlaybackEngine.cpp
    ../src/platform/PlatformScreensaver.cpp
    ../src/network/UrlValidator.cpp
    ../src/ui/BottomControlBar.cpp
    ../src/video/ThumbnailExtractor.cpp
    ../src/ui/SkinButton.cpp
    ../src/ui/SkinRenderer.cpp
    ../src/ui/NinePatchRenderer.cpp
    ../src/ui/PotPlayerSkinCompiler.cpp
    ../src/ui/SkinParser.cpp
    ../src/ui/PaletteSampler.cpp
    ../src/ui/DsfArchiveExtractor.cpp
    ../src/core/Logger.cpp
    ../resources/resources.qrc
)

target_link_libraries(ABRepeatTest PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Test
    ${MPV_LIBRARIES}
    ZLIB::ZLIB
)

target_compile_definitions(ABRepeatTest PRIVATE HAVE_MPV=1)
if(FFMPEG_FOUND)
    target_include_directories(ABRepeatTest PRIVATE ${FFMPEG_INCLUDE_DIRS})
    target_link_libraries(ABRepeatTest PRIVATE ${FFMPEG_LIBRARIES})
    target_compile_definitions(ABRepeatTest PRIVATE HAVE_FFMPEG=1)
endif()

if(WIN32)
    target_compile_definitions(ABRepeatTest PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(ABRepeatTest PRIVATE dwmapi shell32 user32)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(ABRepeatTest PRIVATE Threads::Threads GL)
endif()

add_test(NAME ABRepeatTest COMMAND ABRepeatTest)

# 15. Skin Directives, Ingestion & Palette Sampling Tests (Wave 8.1)
add_executable(SkinDirectiveTest
    unit/test_skin_directives.cpp
    ../src/ui/SkinParser.cpp
    ../src/ui/PaletteSampler.cpp
    ../src/ui/DsfArchiveExtractor.cpp
    ../src/ui/PotPlayerSkinCompiler.cpp
    ../src/core/Logger.cpp
)

target_link_libraries(SkinDirectiveTest PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Test
    ZLIB::ZLIB
)

add_test(NAME SkinDirectiveTest COMMAND SkinDirectiveTest)

# 16. Skin Rendering, Nine-Patch Engine & Multi-State Frame Blitting Tests (Wave 8.2)
add_executable(SkinRenderingTest
    unit/test_skin_rendering.cpp
    ../src/ui/NinePatchRenderer.cpp
    ../src/ui/PlayPauseOverlayWidget.cpp
    ../src/ui/SkinRenderer.cpp
    ../src/ui/PotPlayerSkinCompiler.cpp
    ../src/ui/SkinParser.cpp
    ../src/ui/PaletteSampler.cpp
    ../src/ui/DsfArchiveExtractor.cpp
    ../src/core/Logger.cpp
    ../resources/resources.qrc
)

target_link_libraries(SkinRenderingTest PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Test
    ZLIB::ZLIB
)

add_test(NAME SkinRenderingTest COMMAND SkinRenderingTest)

# 17. Theme Manager & Native JSON Theme Engine Tests (Wave 8.3)
add_executable(ThemeManagerTest
    unit/test_theme_manager.cpp
    ../src/theme/ThemeManifest.cpp
    ../src/theme/NativeThemeLoader.cpp
    ../src/theme/ThemeManager.cpp
    ../src/core/AppPaths.cpp
    ../src/settings/SettingsManager.cpp
    ../src/ui/SkinRenderer.cpp
    ../src/ui/NinePatchRenderer.cpp
    ../src/ui/PlayPauseOverlayWidget.cpp
    ../src/ui/PotPlayerSkinCompiler.cpp
    ../src/ui/SkinParser.cpp
    ../src/ui/PaletteSampler.cpp
    ../src/ui/DsfArchiveExtractor.cpp
    ../src/core/Logger.cpp
    ../resources/resources.qrc
)

target_link_libraries(ThemeManagerTest PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Test
    ZLIB::ZLIB
)

add_test(NAME ThemeManagerTest COMMAND ThemeManagerTest)

# 18. Application Visual Regression Tests (Wave 8.4)
add_executable(AppVisualRegressionTest
    ui/test_app_visual_regression.cpp
    ../src/ui/MainWindow.cpp
    ../src/ui/TitleBarWidget.cpp
    ../src/ui/BottomControlBar.cpp
    ../src/ui/SkinButton.cpp
    ../src/ui/PlaylistDrawer.cpp
    ../src/ui/ContextMenuBuilder.cpp
    ../src/ui/OpenUrlDialog.cpp
    ../src/ui/JumpToTimeDialog.cpp
    ../src/ui/MediaInfoDialog.cpp
    ../src/ui/FilterManagerDialog.cpp
    ../src/ui/SubtitleBrowserDialog.cpp
    ../src/ui/ExtendCropDialog.cpp
    ../src/ui/ShaderStackDialog.cpp
    ../src/ui/ChapterBookmarkDialog.cpp
    ../src/ui/SceneBrowserDialog.cpp
    ../src/ui/AbRepeatListDialog.cpp
    ../src/ui/FileNavigatorDialog.cpp
    ../src/ui/ControlBoxDialog.cpp
    ../src/ui/PreferencesDialog.cpp
    ../src/ui/FramelessWindowHelper.cpp
    ../src/platform/PlatformWindowHelper.cpp
    ../src/platform/PlatformSystemInfo.cpp
    ../src/platform/MprisController.cpp
    ../src/ui/FrameCaptureHelper.cpp
    ../src/ui/NinePatchRenderer.cpp
    ../src/ui/PlayPauseOverlayWidget.cpp
    ../src/ui/SkinRenderer.cpp
    ../src/ui/PotPlayerSkinCompiler.cpp
    ../src/ui/SkinParser.cpp
    ../src/ui/PaletteSampler.cpp
    ../src/ui/DsfArchiveExtractor.cpp
    ../src/ui/preferences/PreferencesPageBase.cpp
    ../src/ui/preferences/GeneralPreferencesPage.cpp
    ../src/ui/preferences/PlaybackPreferencesPage.cpp
    ../src/ui/preferences/VideoPreferencesPage.cpp
    ../src/ui/preferences/AudioPreferencesPage.cpp
    ../src/ui/preferences/SubtitlePreferencesPage.cpp
    ../src/ui/preferences/FilterControlPreferencesPage.cpp
    ../src/video/VideoOpenGLWidget.cpp
    ../src/video/ThumbnailExtractor.cpp
    ../src/playlist/PlaylistController.cpp
    ../src/playlist/PlaylistModel.cpp
    ../src/playlist/DplPlaylistParser.cpp
    ../src/playlist/ResumeStore.cpp
    ../src/playlist/BookmarkManager.cpp
    ../src/subtitles/SubtitleManager.cpp
    ../src/input/ActionManager.cpp
    ../src/network/UrlValidator.cpp
    ../src/playback/MpvPlaybackEngine.cpp
    ../src/platform/PlatformScreensaver.cpp
    ../src/theme/ThemeManifest.cpp
    ../src/theme/NativeThemeLoader.cpp
    ../src/theme/ThemeManager.cpp
    ../src/core/AppPaths.cpp
    ../src/settings/SettingsManager.cpp
    ../src/settings/SettingsTransaction.cpp
    ../src/core/Logger.cpp
    ../resources/resources.qrc
)

target_link_libraries(AppVisualRegressionTest PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
    Qt6::OpenGL
    Qt6::OpenGLWidgets
    Qt6::Test
    ZLIB::ZLIB
    ${SQLITE3_LIBRARIES}
    ${MPV_LIBRARIES}
)

target_compile_definitions(AppVisualRegressionTest PRIVATE HAVE_MPV=1)
if(FFMPEG_FOUND)
    target_include_directories(AppVisualRegressionTest PRIVATE ${FFMPEG_INCLUDE_DIRS})
    target_link_libraries(AppVisualRegressionTest PRIVATE ${FFMPEG_LIBRARIES})
    target_compile_definitions(AppVisualRegressionTest PRIVATE HAVE_FFMPEG=1)
endif()

if(WIN32)
    target_compile_definitions(AppVisualRegressionTest PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(AppVisualRegressionTest PRIVATE dwmapi shell32 user32 psapi)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(AppVisualRegressionTest PRIVATE Threads::Threads GL)
    if(Qt6DBus_FOUND)
        target_link_libraries(AppVisualRegressionTest PRIVATE Qt6::DBus)
        target_compile_definitions(AppVisualRegressionTest PRIVATE HAVE_QT_DBUS=1)
    endif()
endif()

add_test(NAME AppVisualRegressionTest COMMAND AppVisualRegressionTest)

# 19. Skin Button Unit Tests (Wave 8.5)
add_executable(SkinButtonTest
    unit/test_skin_button.cpp
    ../src/ui/SkinButton.cpp
    ../src/ui/TitleBarWidget.cpp
    ../src/platform/PlatformWindowHelper.cpp
    ../src/ui/BottomControlBar.cpp
    ../src/video/ThumbnailExtractor.cpp
    ../src/ui/SkinRenderer.cpp
    ../src/ui/NinePatchRenderer.cpp
    ../src/ui/PotPlayerSkinCompiler.cpp
    ../src/ui/SkinParser.cpp
    ../src/ui/PaletteSampler.cpp
    ../src/ui/DsfArchiveExtractor.cpp
    ../src/theme/ThemeManifest.cpp
    ../src/theme/NativeThemeLoader.cpp
    ../src/theme/ThemeManager.cpp
    ../src/core/AppPaths.cpp
    ../src/settings/SettingsManager.cpp
    ../src/core/Logger.cpp
    ../resources/resources.qrc
)

target_link_libraries(SkinButtonTest PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Test
    ZLIB::ZLIB
)
if(FFMPEG_FOUND)
    target_include_directories(SkinButtonTest PRIVATE ${FFMPEG_INCLUDE_DIRS})
    target_link_libraries(SkinButtonTest PRIVATE ${FFMPEG_LIBRARIES})
    target_compile_definitions(SkinButtonTest PRIVATE HAVE_FFMPEG=1)
endif()

if(WIN32)
    target_compile_definitions(SkinButtonTest PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(SkinButtonTest PRIVATE dwmapi shell32 user32)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(SkinButtonTest PRIVATE Threads::Threads)
endif()

add_test(NAME SkinButtonTest COMMAND SkinButtonTest)

# 19. Teardown Lifecycle & Thread Safety Tests (Wave 9.1)
add_executable(TeardownLifecycleTest
    unit/test_teardown_lifecycle.cpp
    ../src/playback/MpvPlaybackEngine.cpp
    ../src/platform/PlatformScreensaver.cpp
    ../src/video/VideoOpenGLWidget.cpp
    ../src/ui/FrameCaptureHelper.cpp
    ../src/network/UrlValidator.cpp
    ../src/settings/SettingsManager.cpp
    ../src/core/Logger.cpp
)

target_link_libraries(TeardownLifecycleTest PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::OpenGL
    Qt6::OpenGLWidgets
    Qt6::Test
    ${MPV_LIBRARIES}
)

target_compile_definitions(TeardownLifecycleTest PRIVATE HAVE_MPV=1)

if(WIN32)
    target_compile_definitions(TeardownLifecycleTest PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(TeardownLifecycleTest PRIVATE dwmapi shell32 user32 opengl32)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(TeardownLifecycleTest PRIVATE Threads::Threads GL)
endif()

add_test(NAME TeardownLifecycleTest COMMAND TeardownLifecycleTest)

# 20. Corrupted & Malformed Media Resilience & Hardware Decoder Fallback Unit/Integration Tests (Wave 9.2)
add_executable(CorruptedMediaTest
    unit/test_corrupted_media.cpp
    ../src/playback/MpvPlaybackEngine.cpp
    ../src/platform/PlatformScreensaver.cpp
    ../src/network/UrlValidator.cpp
    ../src/settings/SettingsManager.cpp
    ../src/core/Logger.cpp
)

target_link_libraries(CorruptedMediaTest PRIVATE
    Qt6::Core
    Qt6::Test
    Qt6::Network
    ${MPV_LIBRARIES}
)

target_compile_definitions(CorruptedMediaTest PRIVATE HAVE_MPV=1)

if(WIN32)
    target_compile_definitions(CorruptedMediaTest PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(CorruptedMediaTest PRIVATE dwmapi shell32 user32 opengl32)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(CorruptedMediaTest PRIVATE Threads::Threads GL)
endif()

add_test(NAME CorruptedMediaTest COMMAND CorruptedMediaTest)

# 21. Telemetry Benchmark & Empirical Statistics Unit Tests (Wave 9.3)
add_executable(TelemetryBenchmarkTest
    unit/test_telemetry_benchmark.cpp
    ../src/playback/MpvPlaybackEngine.cpp
    ../src/platform/PlatformScreensaver.cpp
    ../src/network/UrlValidator.cpp
    ../src/core/Logger.cpp
)

target_link_libraries(TelemetryBenchmarkTest PRIVATE
    Qt6::Core
    Qt6::Test
    Qt6::Network
    ${MPV_LIBRARIES}
)

target_compile_definitions(TelemetryBenchmarkTest PRIVATE HAVE_MPV=1)

if(WIN32)
    target_compile_definitions(TelemetryBenchmarkTest PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(TelemetryBenchmarkTest PRIVATE dwmapi shell32 user32 opengl32 psapi)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(TelemetryBenchmarkTest PRIVATE Threads::Threads GL)
endif()

add_test(NAME TelemetryBenchmarkTest COMMAND TelemetryBenchmarkTest)

# 22. Subsystem Edge-Case Hardening & Final Stability Tests (Wave 9.5)
add_executable(SubsystemHardeningTest
    unit/test_subsystem_hardening.cpp
    ../src/playlist/PlaylistModel.cpp
    ../src/playlist/PlaylistController.cpp
    ../src/playlist/DplPlaylistParser.cpp
    ../src/playlist/ResumeStore.cpp
    ../src/playback/MpvPlaybackEngine.cpp
    ../src/platform/PlatformScreensaver.cpp
    ../src/subtitles/SubtitleManager.cpp
    ../src/input/ActionManager.cpp
    ../src/network/UrlValidator.cpp
    ../src/theme/ThemeManager.cpp
    ../src/core/AppPaths.cpp
    ../src/theme/ThemeManifest.cpp
    ../src/theme/NativeThemeLoader.cpp
    ../src/ui/SkinRenderer.cpp
    ../src/ui/NinePatchRenderer.cpp
    ../src/ui/PotPlayerSkinCompiler.cpp
    ../src/ui/SkinParser.cpp
    ../src/ui/PaletteSampler.cpp
    ../src/ui/DsfArchiveExtractor.cpp
    ../src/settings/SettingsManager.cpp
    ../src/settings/SettingsTransaction.cpp
    ../src/core/Logger.cpp
    ../resources/resources.qrc
)

target_link_libraries(SubsystemHardeningTest PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
    Qt6::Test
    ZLIB::ZLIB
    ${SQLITE3_LIBRARIES}
    ${MPV_LIBRARIES}
)

target_compile_definitions(SubsystemHardeningTest PRIVATE HAVE_MPV=1)

if(WIN32)
    target_compile_definitions(SubsystemHardeningTest PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(SubsystemHardeningTest PRIVATE dwmapi shell32 user32 opengl32 psapi)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(SubsystemHardeningTest PRIVATE Threads::Threads GL)
endif()

add_test(NAME SubsystemHardeningTest COMMAND SubsystemHardeningTest)

# 23. Release Readiness & Single-Instance IPC Tests (Milestone M10 Wave 10.1)
add_executable(ReleaseReadinessTest
    unit/test_release_readiness.cpp
    ../src/core/AppPaths.cpp
    ../src/core/Logger.cpp
    ../src/application/SingleInstanceGuard.cpp
    ../src/theme/ThemeManager.cpp
    ../src/theme/ThemeManifest.cpp
    ../src/theme/NativeThemeLoader.cpp
    ../src/ui/SkinRenderer.cpp
    ../src/ui/NinePatchRenderer.cpp
    ../src/ui/PotPlayerSkinCompiler.cpp
    ../src/ui/SkinParser.cpp
    ../src/ui/PaletteSampler.cpp
    ../src/ui/DsfArchiveExtractor.cpp
    ../src/settings/SettingsManager.cpp
    ../resources/resources.qrc
)

target_link_libraries(ReleaseReadinessTest PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
    Qt6::Test
    ZLIB::ZLIB
)

if(WIN32)
    target_compile_definitions(ReleaseReadinessTest PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(ReleaseReadinessTest PRIVATE dwmapi shell32 user32)
elseif(UNIX AND NOT APPLE)
    target_link_libraries(ReleaseReadinessTest PRIVATE Threads::Threads GL)
endif()

add_test(NAME ReleaseReadinessTest COMMAND ReleaseReadinessTest)

# Ensure all CTest targets run with proper Qt platform, theme directory, and toolchain PATH
set(_JONAKI_ALL_TESTS
    SettingsTest
    PlaybackEngineMockTest
    MpvPlaybackIntegrationTest
    SkinParserTest
    PlaylistTest
    SubtitleTest
    AudioVideoFilterTest
    PreferencesDialogTest
    FrameCaptureTest
    OpenUrlDialogTest
    NetworkStreamingTest
    HwdecProfileTest
    ABRepeatTest
    SkinDirectiveTest
    SkinRenderingTest
    ThemeManagerTest
    AppVisualRegressionTest
    SkinButtonTest
    TeardownLifecycleTest
    CorruptedMediaTest
    TelemetryBenchmarkTest
    SubsystemHardeningTest
    ReleaseReadinessTest
)

if(WIN32)
    get_filename_component(JONAKI_TOOLCHAIN_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set_tests_properties(${_JONAKI_ALL_TESTS}
        PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=${JONAKI_TEST_QPA_PLATFORM};JONAKI_MPV_AO=null;JONAKI_THEMES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/../resources/themes"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${JONAKI_TOOLCHAIN_BIN}"
    )
elseif(UNIX AND NOT APPLE)
    set_tests_properties(${_JONAKI_ALL_TESTS}
        PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=${JONAKI_TEST_QPA_PLATFORM};JONAKI_MPV_AO=null;JONAKI_MPV_VO=null;JONAKI_THEMES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/../resources/themes"
    )
else()
    set_tests_properties(${_JONAKI_ALL_TESTS}
        PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=${JONAKI_TEST_QPA_PLATFORM};JONAKI_THEMES_DIR=${CMAKE_CURRENT_SOURCE_DIR}/../resources/themes"
    )
endif()





