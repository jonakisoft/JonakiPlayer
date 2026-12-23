# Changelog

All notable changes to **JonakiPlayer** are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

---

## [0.1.5] - 2026-12-23

### Added
- **Round-8 PotPlayer Parity Closure (`GAP-R8-01` – `GAP-R8-11`)**:
  - Playlist internal drag-and-drop row reordering (`PlaylistModel` MIME + `InternalMove`) and 3-way `When files opened` policy (`SelectedOnly`, `SimilarFiles`, `AllMediaFiles`).
  - Startup `PlayLastPlayed` & `RestoreWindowState`, plus PotPlayer CLI switches (`/simple` for File Navigator, writable `config=<name>` profile `.ini` override, and `/autoplay` playlist fallback).
  - Capture options (`StoreInMediaFolder`, `IncludeSubtitles`), clipboard helpers (`CopyMediaName`, `CopyMediaPathAndName`), `DisableDefaultHotkeys`, `Skin/TouchMode` preference checkbox, and `9` Recall Custom Window Size.
  - Subtitle enhancements: `Add Subtitle...`, `Align Center`, horizontal/vertical spacing (`Alt+Num+4/6/2/8`), numeric ms sync dialog, `Save Subtitle As...` (`Ctrl+Alt+S`), conditional bottom margin, and `FadeEffect`.
  - Stereo Audio Balance pan (`-1.0..+1.0`), 3D `Swap L/R` & filename tag auto-detection, Auto-Rotate `180/270`, fine `0.1s` A-B shift hotkeys, `Alt+\` Marked Section repeat, 4 additional GLSL shaders (`wave`, `sphere`, `letterbox`, `mask_box` — 25 total), and `Deband` / `Gradual Denoise` / `Motion Blur` video filters.

### Fixed
- **Round-8 Defect Remediation (`BUG-01` – `BUG-08`)**: Preserved `SettingsManager` typed schemas and `[Hotkeys]` strings across INI load, fixed finite N-pass A-B loop pass counting and `loadMedia()` track/loop resets, fixed `StoreInMediaFolder` + `s_lastSavedPath` mutex safety, fixed `SubtitleBrowserDialog` delay baking, selected embedded track FPS conversion, UTF-8 BOM / UTF-16BE decoding, `VideoOpenGLWidget` `Alt+Drag` 0..100 margin clamping, `BottomControlBar` tooltip popup teardown and `setTouchMode()` sprite preservation, folder-open media resolution & `AutoHide` width math, and identity-based `PlaylistController` queue reconciliation.
- **CI, Sanitizer & Packaging Hardening**:
  - Eliminated Clang 14 structured-binding lambda capture errors in `PlaylistController::probeMissingDurationsAsync()`.
  - Set `0755` permissions on temporary `AppDir` in `packaging/linux/build_appimage.sh` for `appimagetool`.
  - Replaced external `QProcess` HTTPS server spawning in `NetworkStreamingTest` with in-process `QSslSocket` TLS support to eliminate TSan `ForkAfter` crashes under `libQt6Core`.
  - Added sequence-tagged async `mpv_set_property_async` write/ack synchronization (`AsyncPropSync`) in `MpvPlaybackEngine` for `speed`, `volume`, and `mute`, resolving TSan property-change overwrite races.
  - Resolved Windows 8.3 short paths (`RUNNER~1`) and isolated inherited PowerShell 7 `PSModulePath` in `tools/verify_standalone_package.py` so Windows PowerShell 5.1 `Expand-Archive` runs reliably under `pwsh` GitHub Actions steps.
- Verified `23/23` CTest targets locally and all GitHub Actions jobs (`Windows CI`, `Ubuntu 22.04/24.04 GCC & Clang`, `Debian 12 .deb`, `Ubuntu 22.04 AppImage`, `UBSan`, `ASan + LSan`, `TSan`).

## [0.1.4] - 2026-12-15

### Added
- **Clean Transparent Logo & Hicolor Icons**: Regenerated transparent RGBA SVG/PNG/ICO brand logo assets (`resources/icons/`, `packaging/linux/icons/hicolor/`).
- **Rounds 2–7 PotPlayer Parity Closure**: Added 21 clean-room GLSL shaders (`resources/shaders/`), `ShaderStackDialog` (`Shift+P`/`Ctrl+Alt+P`) with genuine `PREKERNEL`/`OUTPUT` stage separation, `ExtendCropDialog` (`Ctrl+Shift+Q`) & presets, `FilterManagerDialog` (`Ctrl+F`), `ChapterBookmarkDialog` (`H`) with URL bookmarks & editable timestamps, `SceneBrowserDialog` (`Shift+Z`/`Alt+Z`), `AbRepeatListDialog` (`Shift+\`) with sequential section advancement & `delayMs` pauses, `FileNavigatorDialog` (`F12`), `.cue`/`.xspf`/`.pls`/`.asx`/`.wpl` playlists, `PlaylistDrawer` multi-tab albums/Auto-Hide/Queue (`Alt+Q`)/Undo (`Ctrl+Z`)/Filter (`Ctrl+S`), `AudioSkin.xml` & `TouchTop/TouchBottom` compilation, `360° VR` projection, `BossKey`, top-level subtitle save/FPS actions (`Alt+S`, `Ctrl+Shift+S`), capture filename templates, modifier mouse gestures (`Ctrl/Alt+Drag`), sibling-window snapping, and full `src/platform/` isolation (`PlatformWindowHelper`, `PlatformScreensaver`, `PlatformSystemInfo`, `MprisController`).

### Fixed
- **Parity & Stability Hardening (Rounds 2–7)**: Eliminated duplicate `Ctrl+H` hotkey (`VideoFxDeblock` -> `Ctrl+Shift+D`), preserved `Audio/OutputDevice` across deferred engine setup, guarded `PlaylistDrawer::leaveEvent()` against popups/modals, preserved `PreResizeShaders` across quick pixel-shader switches, isolated CUE `ResumeStore` entries, added deferred `DeleteCurrentMedia` retry + `.pbf` cleanup, synced `Audio/PitchCorrection`, and unified `TrayBehavior` taskbar/tray handling.

## [0.1.3] - 2026-12-13

### Added
- **Chapters, Seekbar Thumbnails & Jump-to-Time (`G`)**: Added mpv chapter enumeration (`chapter-list`/`chapter`), seekbar chapter ticks and buffered-range fill (`demuxer-cache-duration`), asynchronous FFmpeg hover thumbnail previews (`ThumbnailExtractor`), `Playback -> Chapters` menu, and `JumpToTimeDialog` (`G`).
- **Media & System Info (`Ctrl+F1`)**: Added tabbed `MediaInfoDialog` displaying container, video, audio, subtitle tracks, and live playback telemetry with `Copy Info`.
- **Secondary Subtitles & Subtitle Browser (`Alt+E`)**: Added `secondary-sid` track selection, subtitle reload (`Ctrl+Alt+Y`), extended `CaptionStyle` (`Bold`, `Italic`, `OpaqueBox`, `ShadowOffset`, `RenderInMargins`), and searchable `SubtitleBrowserDialog` (`Alt+E`).
- **Audio Output Routing & External Audio**: Added live `audio-device-list` enumeration, channel layout (`audio-channels`), S/PDIF passthrough (`audio-spdif`), and `Load External Audio...` (`audio-add`).
- **Multi-Tab Playlists, `.pbf` Bookmarks & Sort Modes**: Added persistent `.dpl` album tabs (`<appDataDir>/playlists/`), duration column, multi-select `Del` removal, `.m3u` export, `BookmarkManager` (`.pbf` I/O), and expanded sort modes.
- **GLSL Pixel Shaders (`S`), Transforms & Capture**: Bundled 6 clean-room GLSL shaders (`resources/shaders/`), `S` shader cycling, H/V flip and stretch, sequential frame capture (`Ctrl+G`), `stream-record`, window opacity presets, minimize-to-tray, and Desktop Wallpaper toggle.
- **Editable Hotkeys & Extended CLI Parity**: Expanded `ActionManager` to 65+ actions with `[Hotkeys]` persistence, conflict-checked hotkey editor, Win32 `WM_APPCOMMAND` media keys, and `/current`, `/insert`, `/autoplay`, `/sort`, `/randomize`, `/clipboard`, `/folderdlg`, `/aud=`, `/user_agent=`, `/referer=`, `/headers=`, `/title=`, `/volume=`, and `-` (`stdin`).

### Changed & Fixed
- **Preference & State Synchronization (Phase A)**: Unified 10-band EQ presets (`AudioPresets.h`) and saturation scaling (`VideoColorUtils.h`) across Control Box and Preferences, wired dynamic `m_lblActiveHwdec`, startup window size/position restore, tooltip toggle, `JumpKeyframe`, `PreventScreenSaver` (+ Win32 `SetThreadExecutionState`), `AutoAddSimilarFiles`, bidirectional `RepeatMode`, OSD time/codec toggles, `NetworkCacheKb`, `MultiThreadDecoding`, `ColorRange`, and persistent `.dsf` skin extraction (`<appDataDir>/skins/`).

## [0.1.2] - 2026-12-13

### Added
- **Non-Modal Floating Control Box (`ControlBoxDialog`, `F7` / Gear button)**: PotPlayer-style 4-tab tool window (`Video`, `Audio`, `Subtitles`, `Playback`) with live brightness/contrast/saturation/hue/zoom sliders, aspect/rotation/deinterlace controls, volume/EQ presets/normalizer/audio-sync, subtitle sync/font-size/vertical-margin, playback speed/frame-step/A-B loop, and playback order controls.
- **PotPlayer Zoom, Pan, Window Scaling & Color Ergonomics**: Added `Ctrl+Wheel` and Numpad `+`/`-`/`5`/`2`/`4`/`6`/`8` (`video-zoom`/`video-pan-x`/`video-pan-y`), `Ctrl+Enter` fill/crop toggle (`panscan`), `1`–`4` native video scaling (`0.5x`/`1.0x`/`1.5x`/`2.0x`), `Q`/`W`/`E`/`R`/`T`/`Y`/`U`/`I`/`O` live video color hotkeys, and Recent Files history menu (`History / RecentFiles`).
- **Playlist Drawer Search, Reordering & Context Menu**: Added live text filtering (`QSortFilterProxyModel`), Move Up/Down (`▲`/`▼`), Sort by Name, and right-click context actions inside `PlaylistDrawer`.

### Changed & Fixed
- **PotPlayer Docked Layout & Control Cell Strip**: Docked `PlaylistDrawer` full-height on the right beside `(VideoWidget + BottomControlBar)`, upgraded `BottomControlBar` to 40px flush transport cells with 1px vertical dividers, uniform `HH:MM:SS` time display with clickable remaining-time toggle, live hover seekbar timestamp preview, control bar mouse-wheel volume/seek support, and `Qt::NoFocus` buttons so playback shortcuts never lose focus.
- **Easy-Drag & Fullscreen UX**: Added left-button video canvas dragging (`Mouse / PreventOutsideDrag`), middle-click fullscreen toggle, fullscreen hover keep-alive while cursor rests on chrome bars, outer 1px border removal in maximized/fullscreen states, and `Segoe UI` OSD styling wired to `OSD` preferences.
- **Stay-on-Top In-Place HWND Update (Zero Flicker)**: Replaced `QWidget::setWindowFlag(Qt::WindowStaysOnTopHint)` on Windows with in-place `SetWindowPos(hwnd, HWND_TOPMOST / HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE)`, eliminating native `HWND` destruction/recreation and second-window flash on Pin / `Ctrl+T`.
- **Title Bar Chrome & HiDPI Vector Icons**: Replaced blurry 1x raster/emoji button fallbacks in `default_dark`, `classic_navy`, and `clean_light` themes with crisp anti-aliased `QPainter` vector glyphs in `SkinButton`, added a dedicated 5th Fullscreen caption button in `TitleBarWidget`, synchronized Pin/Maximize state visual feedback, and modernized typography to `Segoe UI`.

## [0.1.1] - 2026-12-10

### Fixed
- **Windows GUI Subsystem (`WIN32_EXECUTABLE`)**: Eliminated stray console window on GUI launch while preserving `--version` and `--help` output when attached to a console or piped.
- **Embedded OpenGL Video Output (`vo=libmpv`)**: Configured `MpvPlaybackEngine` for embedded `mpv_render_context` presentation inside `VideoOpenGLWidget`, eliminating the separate `mpv` window and black viewport.
- **High-DPI Frameless Windowing**: Scaled `WM_NCHITTEST` border margins by DPI, disabled resize borders while maximized/fullscreen, used cursor global-to-local coordinates for title-bar drag, and added 12px `WM_WINDOWPOSCHANGING` monitor work-area edge snapping (`SnapToEdge`).
- **OpenGL & Controls Stability**: Added `QOpenGLContext::aboutToBeDestroyed` teardown handling, click-to-seek and click-to-volume slider groove events, `PauseOnMinimize` / `PauseOnFocusLost` lifecycle handling, and startup settings persistence fixes (`JonakiPlayer.ini` path unification and bool string coercion).

### Added
- **Playlist End-of-File Auto-Advance**: Connected `eof-reached` / `END_FILE` events cleanly to `PlaylistController::playNext()` (`Sequential`, `RepeatOne`, `RepeatAll`, `Shuffle`) and synchronized `PlaylistDrawer` order state.
- **PotPlayer Menus, Track Switching & Shortcuts (`REV-020`)**: Added `Audio Track` (`Alt+A`), `Subtitle Track` (`Alt+L`), `Video Rotation`, `Repeat / Playback Order`, `Always on Top` (`Ctrl+T`), `Jump to Beginning` (`Backspace`), `Show Playback Info` (`Tab`), and fixed `Shift+?` (`Qt::Key_Question`) audio sync reset.
- **Subtitle & Audio Settings Wiring**: Connected `AutoLoadSameName`, `SearchSubfolders` (`subs/`, `subtitles/`), `LanguagePriority`, `DelayStep`, `VerticalMargin` (`sub-pos`), `AutoRotate`, and `dynaudnorm` peak/gain parameters.
- **PotPlayer CLI Parity**: Added `/new`, `/add`, `/filedlg`, `/urldlg`, `/sub=`, `/seek=`, and `-h`/`--help` support.

## [0.1.0] - 2026-11-23

### Added

#### Core Playback Engine & Hardware Acceleration
- High-performance multimedia playback core integrated with `libmpv` and `FFmpeg` (`avformat`, `avcodec`, `avutil`, `swscale`).
- Comprehensive container and codec support across local files (MKV, MP4, AVI, WebM, TS, FLV, MP3, FLAC, AAC, OGG, WAV).
- Hardware-accelerated video decoding (`hwdec=auto-safe`, D3D11VA, DXVA2, NVDEC, VAAPI) with automatic fallback to software decoding.
- Direct OpenGL frame presentation via `mpv_render_context` onto an isolated OpenGL FBO surface (`VideoOpenGLWidget`).
- Precision frame stepping forward (`F`) and reverse (`D`), playback speed adjustment (0.2x to 3.0x with pitch correction), and A-B repeat looping (`[`, `]`, `\`).
- Automatic playback position tracking and resume prompts backed by an embedded SQLite database (`MediaInfo.sdb`).

#### User Interface & Desktop Interaction
- Frameless, borderless window presentation matching Daum/Kakao PotPlayer default geometry (723 × 399) with native Windows DWM `WM_NCHITTEST` edge resizing and DPI scaling.
- Custom 31px title bar with menu triggers, window controls, and top-pinned state toggles.
- Bottom transport bar featuring timeline seekbar, buffer progress indicators, time readout, and volume slider (0–100%) with volume boost up to 200% and mute toggle.
- Comprehensive PotPlayer-faithful right-click context menu hierarchy (`Open`, `Playback`, `Audio`, `Video`, `Subtitles`, `Playlist`, `Preferences`, `About`, `Exit`) modeled against the 886-entry reference catalog (`menu_hierarchy.json`).
- Fullscreen mode with idle mouse cursor and transport auto-hiding during playback.

#### Playlist Management & History
- Collapsible right-docked playlist drawer (`F8`) expanding window geometry from 723px to 1003px.
- Full parser and serializer for Daum Playlist format (`.dpl`), M3U, and M3U8 files.
- Recursive directory and multi-file drag-and-drop ingestion with queue management, search/filter, shuffle, and repeat modes.

#### Subtitle Engine & On-Screen Display (OSD)
- Multi-format subtitle support (`.srt`, `.ass`/`.ssa`, `.vtt`, `.sub`, `.smi`).
- Automatic external subtitle auto-discovery prioritized by language tags and format ranking.
- Real-time subtitle synchronization adjustments (`<` and `>` hotkeys by 0.5s increments) and visibility toggling with OSD feedback.
- Multi-subpage subtitle preferences dialog (`Preferences → Subtitles`): Language Priority, Font & Styling, and Sync & Placement.

#### Audio & Video Processing Filters
- 10-band graphic equalizer (31 Hz to 16 kHz, -12 dB to +12 dB clamping) with live filter updates.
- Dynamic audio normalization filter (`dynaudnorm`) coexisting with equalizer settings.
- Real-time audio delay synchronization adjustments (`Shift+<` and `Shift+>`) by 0.05s increments.
- Video aspect ratio overrides (Default, 16:9, 4:3, 16:10, 1:1, custom) and hardware/software deinterlacing (`Ctrl+I`).

#### Advanced Streaming & Frame Capture
- Network streaming for HTTP, HTTPS, HLS, and DASH streams with strict TLS certificate verification and sensitive query parameter redaction (AWS, Azure SAS, CloudFront, GCS).
- Non-blocking, thread-safe asynchronous frame snapshot capture to PNG, JPG, and BMP (`Ctrl+E`) coordinated with application shutdown guards.

#### Unified Skin & Theme Engine
- Format-agnostic Common Intermediate Representation (`SkinThemeModel`) decoupling skin parsing from GUI rendering.
- Native clean-room JSON theme engine (`theme.json` v1.0) with semantic color tokens, SVG vector rendering, and three bundled clean-room themes (`default_dark`, `classic_navy`, `clean_light`).
- Sandboxed extractor for PotPlayer `.dsf` skin archives (`DsfArchiveExtractor`) with Zip-Slip protection, dynamic palette sampling (`PaletteSampler`), and 7-step atomic theme switching with rollback.

#### Application Release Readiness & Packaging (Milestone M10)
- **Single-Source Versioning:** Version `0.1.0` defined in `CMakeLists.txt` propagating to generated `src/core/Version.h`, `JonakiApplication::applicationVersion()`, CLI `--version` / `-v`, and Windows PE metadata (`JonakiPlayer.rc`).
- **3-Tier Data Routing & Portable Mode:** `AppPaths` subsystem with automatic portable mode activation via `portable.flag` adjacent to the executable, routing configuration and cache to a local `data/` directory with zero `%APPDATA%` writes. Developer paths completely purged.
- **Windows Application Manifest:** Embedded PE manifest declaring `PerMonitorV2` DPI awareness, Windows 10/11 compatibility GUIDs, Common Controls v6, and long-path awareness.
- **Cross-Platform Single-Instance IPC:** Single-instance enforcement via `QLocalServer`/`QLocalSocket` forwarding media paths to the active primary window, with `--new-instance` flag to bypass.
- **Windows Standalone Portable Bundle:** Distributable portable ZIP (`JonakiPlayer-0.1.0-windows-x64-portable.zip`) packaged using standard Deflate compression, compatible with native Windows Explorer and PowerShell `Expand-Archive`.
- **Inno Setup 6 Windows Installer:** Professional installer (`JonakiPlayer-0.1.0-windows-x64-setup.exe`) supporting per-user (`%LOCALAPPDATA%`) and all-users (`%ProgramFiles%`) installations, opt-in file associations (.mp4, .mkv, .avi, .mp3, etc.), clean uninstall, and desktop/start-menu shortcuts.
- **Linux Desktop Integration:** Canonical reverse-DNS application ID `org.jonakiplayer.JonakiPlayer`, XDG desktop entry, AppStream `.metainfo.xml`, 7 hicolor icon sizes (16x16 to 512x512), and Wayland desktop-file ID registration via `setDesktopFileName()`.
- **CPack Debian (.deb) Packaging:** Automated Debian 12+ `.deb` package generation with dynamic `shlibdeps` dependency resolution and RPATH hygiene.
- **Ubuntu 22.04 AppImage Recipe:** Self-contained Linux AppImage build script (`build_appimage.sh`) bundling Qt 6 and application assets for broad Linux distribution compatibility.
- **Automated CI & Release Pipelines:** GitHub Actions workflows for Windows (`windows-ci.yml`) and Linux (`linux-ci.yml` with Debian 12 Bookworm container and Ubuntu 22.04 AppImage jobs), plus automated release publishing workflow (`release.yml`).
- **Cryptographic Verification:** Automated SHA-256 manifest generation (`dist/SHA256SUMS.txt`) and unified `packaging/THIRD_PARTY_NOTICES.txt` documenting all open-source licenses and source code offers.

### Changed
- Standardized all repository URLs, bug trackers, and metadata references to canonical `https://github.com/jonakisoft/JonakiPlayer`.
- Expanded automated regression test suite to 23 passing CTest targets covering unit logic, integration, GUI, themes, and release packaging readiness.

### Known Limitations
- **Unsigned Windows Binaries:** Binaries and installer are currently unsigned (no commercial EV Authenticode certificate). Microsoft Defender SmartScreen displays an "Unknown Publisher" prompt upon first launch.
- **Portable Package Footprint:** The Windows portable ZIP is ~95.8 MiB (~100.4 MB compressed; ~328 MB extracted) to guarantee standalone execution across clean Windows installations without requiring external runtimes.
- **PotPlayer Skin Directive Parity:** In compliance with clean-room isolation (`TDR-011`), proprietary `.dsf` skins with undocumented or complex binary directives fall back to clean-room QSS/SVG styling.
- **External Release Gates:** Remote GitHub Actions execution, native Linux Debian desktop GUI testing, and the 2-hour continuous soak test are external release gates scheduled for post-M10 user staging.

---

## [0.0.1] - 2026-11-09

### Added
- Established clean-room directory hierarchy for core, playback, ui, audio, video, subtitle, settings, input, platform abstractions, tests, and documentation.
- Integrated REA (Reverse Engineer Anything) for clean-room reference reconnaissance and string catalog auditing.
- Established GSD (Get Shit Done) engineering framework and automated verification protocols.
- Verified Daum PotPlayer 64-bit reference installation and cataloged command IDs, menu structures, and skin archives.
