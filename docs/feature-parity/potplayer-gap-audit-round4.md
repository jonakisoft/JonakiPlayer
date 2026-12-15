# PotPlayer vs. JonakiPlayer — Round-4 Empirical Gap Audit & Closure Plan

> **Date:** 2026-12-14  
> **Baseline:** v0.1.3 (Post-Round-3 Waves 1–5)  
> **Methodology:** Deep empirical inspection of `src/`, `resources/reference/menu_hierarchy.json`, `docs/reverse-engineering/`, and `C:\Program Files\DAUM\PotPlayer\`.

---

## Part 1: Empirical Round-4 Gap Inventory

### 1.1 Critical Bugs & State Sync Defects (`P0`)
1. **`"Default"` vs `"default"` aspect ratio case mismatch (`SettingsManager.cpp`, `MpvPlaybackEngine.cpp`, `ControlBoxDialog.cpp`):**
   - `"Default"` stored by `SettingsManager`/`VideoPreferencesPage` is passed verbatim to `video-aspect-override` (only lowercase `"default"` mapped to `"-1"`), while `ControlBoxDialog` expects `"default"`.
2. **`MpvPlaybackEngine::m_recording` stuck `true` after stop/EOF (`MpvPlaybackEngine.cpp`):**
   - `stop()`, `loadMedia()`, and `MPV_EVENT_END_FILE` never reset `m_recording = false` or clear `stream-record`.
3. **`PlaylistController` index & queue desync on album switch, sort, move, remove, dedupe (`PlaylistController.cpp`, `PlaylistDrawer.cpp`):**
   - Mutating `PlaylistModel` directly from `PlaylistDrawer` without remapping `m_currentIndex` or resetting on album switches corrupts `playNext()` and `saveCurrentResumePosition()`.
4. **`SettingsTransaction` defaults/export divergence & `PreferencesDialog` missing Import (`SettingsTransaction.cpp`, `SettingsManager.cpp`, `PreferencesDialog.cpp`):**
   - `resetToDefaults()` writes outdated strings that don't match preference combo boxes; `exportToFile()` uses a stale partial key list and `"true"`/`"false"`; `SettingsManager::loadFromFile()` uses narrow `std::ifstream`; `PreferencesDialog` lacks `"Import Settings..."`.
5. **`ControlBoxDialog` Subtitle Size/Position sliders don't persist or sync (`ControlBoxDialog.cpp`):**
   - `m_sldSubSize` & `m_sldSubMargin` fail to update `Subtitles/FontSize` / `Subtitles/VerticalMargin` or sync in `syncFromEngine()`.
6. **`ContextMenuBuilder` `"Load Subtitle..."` leaves `m_lastExternalSubPath` stale (`ContextMenuBuilder.cpp`):**
   - Bypasses `MainWindow::dispatchPlayerAction(PlayerAction::LoadSubtitle)`, breaking `Alt+E` Subtitle Browser sync.

### 1.2 Major Feature & Preferences Parity Gaps (`P1`)
7. **Audio Visualization missing (`IdleLogoOverlay`, `ContextMenuBuilder.cpp`):**
   - Audio-only playback lacks Spectrum/Waveform visualization modes (`Audio -> Visualization`).
8. **Skip Intro / Outro completely missing (`PlaybackPreferencesPage.cpp`, `MainWindow.cpp`, `ActionManager.cpp`):**
   - PotPlayer Opening/Ending auto-skip + chapter keyword skip (`Shift+'`, `'`) not implemented.
9. **Drag-and-Drop subtitles/URLs & Clipboard Paste (`Ctrl+V`) missing (`MainWindow.cpp`, `ActionManager.cpp`, `PlaylistDrawer.cpp`):**
   - Dropping `.srt`/`.ass`/URLs is ignored; dropping media when another track is active doesn't start playback; `Ctrl+V` paste-open is missing.
10. **Playlist formats (`.pls`, `.asx`, `.wpl`), multi-file Open dialog (`getOpenFileNames`), and filter list alignment (`PlaylistController.cpp`, `MainWindow.cpp`).**
11. **Capture & Recording depth (`FrameCaptureHelper.cpp`, `PreferencesDialog.cpp`, `ContextMenuBuilder.cpp`):**
    - Consecutive image capture lacks interval/max-count/mode configuration UI; audio-only recording (`Shift+G`) and Capture preferences tab/settings are missing.
12. **General & Playback preferences wiring (`GeneralPreferencesPage.cpp`, `PlaybackPreferencesPage.cpp`, `SingleInstanceGuard.cpp`, `BottomControlBar.cpp`, `MainWindow.cpp`, `PlatformWindowHelper.cpp`):**
    - Missing GUI settings for Multiple Instances, Minimize/Close to Tray, Seekbar thumbnail/chapter/bookmark/tooltip visibility toggles, configurable OSD auto-hide delay (`OSD/HideDelayMs`), expanded mouse wheel actions (Speed, Zoom, Brightness, Frame Step, Playlist Prev/Next), `Audio/KeepDelayAcrossFiles` / `Subtitles/KeepDelayAcrossFiles`, and OS-wide Windows `RegisterHotKey` for global media keys.
13. **`OpenUrlDialog` & `UrlValidator` enhancements (`OpenUrlDialog.cpp`, `UrlValidator.cpp`):**
    - Missing collapsible User-Agent/Referer/Headers inputs, immediate INI flush on Clear/Delete history, and `ftp://`, `ftps://`, `dav://`, `davs://`, `udp://`, `rtp://`, `smb://` schemes.
14. **`MpvPlaybackEngine` transform/resize/telemetry fixes (`MpvPlaybackEngine.cpp`):**
    - `setAutoRotate()` clobbers manual `m_videoRotation`; `setVideoResizeMethod("Original")` sets `downscale-big` (prevents upscaling small videos in fullscreen); `getDetailedMediaInfo()` reads bitrates as INT64 instead of DOUBLE and omits HDR/colorimetry/hr-channels.
15. **`ControlBoxDialog` tab completeness (`ControlBoxDialog.cpp`):**
    - Missing Flip H/V, Stretch Reset, Extend/Crop & 3D quick controls on Video tab; PreAmp & Pitch Correction on Audio tab; Bold/Italic/Opaque & track selectors on Subtitles tab; Chapter Prev/Next, Fine A-B shift, Skip toggle on Playback tab.

### 1.3 Minor Polish & Parity Gaps (`P2`)
16. **`MainWindow::showPlaybackInfoOsd()` title fallback + `Shift+Tab` Short Info OSD.**
17. **`snapWindowToScale()` using `getVideoDisplayDimensions()`, Window Center/Resize shortcuts (`Ctrl+Alt+Num+5`, `Ctrl+Alt+Num++/-`).**
18. **`MediaInfoDialog` HDR/colorimetry, `delayedFrameCount`, `totalAvsyncChange`, active filter graph/shaders, live auto-refresh, Copy/Export `.txt`.**
19. **`SubtitleBrowserDialog` direct `"Save .srt (Alt+S)"` & `"Save as Video Name"`, plus `CycleSecondarySubtitle` (`Alt+Shift+L`).**
20. **`PlaylistDrawer` Trash Delete (`Shift+Del`), Rename File on Disk, Copy/Paste items, Play in New Instance.**

---

## Part 2: 5-Wave Closure Plan

1. **Wave 1 — Critical Correctness & State Sync (`P0`):**
   - Aspect ratio case normalization, `m_recording` reset lifecycle, `PlaylistController` model-mutation remapping, `SettingsManager`/`SettingsTransaction` unification + UTF-8 path I/O + Preferences `"Import Settings..."`, `ControlBoxDialog` subtitle sync, and `ContextMenuBuilder` `LoadSubtitle` sync.
2. **Wave 2 — Engine, Audio Visualization, Skip Intro/Outro & Capture Config:**
   - `MpvPlaybackEngine` auto-rotate/resize-method/per-file-delay-keep/HDR-bitrate fixes; clean-room Audio Visualization overlay + menu (`Off`, `Spectrum Bars`, `Waveform`, `Floating Peak Bars`); Skip Intro/Outro rules, hotkeys, and playback hooks; Sequential Capture config dialog + Audio-Only Recording (`Shift+G`) + Capture preferences sub-page.
3. **Wave 3 — Preferences Completeness, Drag-Drop/`Ctrl+V`, `OpenUrlDialog`, Tray & Windows Global Media Hotkeys:**
   - Wire dropped subtitles/URLs + `Ctrl+V` Paste Open/Playlist; add Multiple Instances, Minimize/Close to Tray, Seekbar display toggles, `OSD/HideDelayMs`, expanded Wheel actions, and Win32 `RegisterHotKey` media keys; upgrade `OpenUrlDialog` (User-Agent/Referer/Headers + flush) & `UrlValidator`.
4. **Wave 4 — Multi-Format Playlists, `ControlBoxDialog`, `MediaInfoDialog`, `SubtitleBrowserDialog` & Window Actions:**
   - Add `.pls`/`.asx`/`.wpl` parsing, multi-file `getOpenFileNames()`, `PlaylistDrawer` Trash/Rename/Copy/Paste/New-Instance; complete all 4 `ControlBoxDialog` tabs; upgrade `MediaInfoDialog` (HDR/filters/refresh/export); add `SubtitleBrowserDialog` direct Save + `CycleSecondarySubtitle` (`Alt+Shift+L`); fix `snapWindowToScale()` DAR + add window center/step & `Shift+Tab` Short OSD.
5. **Wave 5 — Regression Tests & Full Verification:**
   - Expand unit & visual regression tests covering Round-4 features/fixes, rebuild cleanly (`cmake --build build -j 4`), verify `ctest --test-dir build --output-on-failure` (`100%` pass), run static validators, and record results.

---

## Scope Boundaries (Unchanged)
- Hardware tuners (`/cam`, `/atv`, `/dtv`), optical disc drives (`/dvd`, `/cd`), Kakao live broadcasts (`OUT-01`), and adware (`OUT-02`) remain out of scope per `.gsd/SPEC.md`.
- Native Linux Wayland/X11 desktop run, remote GitHub Actions CI run inspection, and 2-hour soak test remain external Phase E gates.

---

## Part 3: Execution & Verification Summary (Waves 1–5)

1. **Wave 1 — Critical Correctness & State Sync (`P0`):**
   - `MpvPlaybackEngine::setAspectRatio()` and `ControlBoxDialog::syncFromEngine()` normalize `"Default"`/`"default"` case-insensitively (`-1`).
   - `MpvPlaybackEngine` resets `m_recording` and clears `stream-record` in `stop()`, `loadMedia()`, and `MPV_EVENT_END_FILE`.
   - `PlaylistController` reconciles `m_currentIndex` and `m_playbackQueue` on `PlaylistModel` `rowsRemoved`, `rowsMoved`, and `modelReset` via tracked file path, plus `setCurrentIndexExplicit()` wired in `PlaylistDrawer::switchAlbumTab()` / `addNewAlbumTab()`.
   - `SettingsManager` uses UTF-8 `std::filesystem::path` and exposes `snapshotAll()`, `SettingsTransaction` aligns defaults and merges all sections on `exportToFile()` (`"1"`/`"0"` booleans), `SettingsManager::resetToDefaults()` includes `[General]` keys, and `PreferencesDialog` adds `&Import Settings...`.
   - `ControlBoxDialog` persists/syncs `Subtitles/FontSize` and `Subtitles/VerticalMargin`; `ContextMenuBuilder` `"Load Subtitle..."` routes via `PlayerAction::LoadSubtitle` to keep `m_lastExternalSubPath` synced for `Alt+E`.
2. **Wave 2 — Engine, Audio Visualization, Skip Intro/Outro & Capture Config (`P1`):**
   - `MpvPlaybackEngine` preserves manual `m_videoRotation` in `setAutoRotate()`, fixes `"Original"` / `"Original Size (1:1)"` / `"Match Window Size"` resize modes, honors `KeepAudioSync`/`KeepSubSync` across files, reads bitrates via `MPV_FORMAT_DOUBLE` plus HDR/colorimetry (`primaries`, `gamma`, `colormatrix`, `sig-peak`, `hr-channels`), and implements `startAudioRecording()` (`vid=no` + `stream-record`).
   - `IdleLogoOverlay` adds 30 fps clean-room Audio Visualization (`Off`, `Spectrum Bars`, `Waveform`, `Floating Peak Bars`) and `ContextMenuBuilder` exposes `Audio -> Audio Visualization`.
   - Added Skip Intro / Outro & Chapter auto-skip (`Shift+'`, `'`) in `ActionManager`, `PlaybackPreferencesPage`, `MainWindow`, and `ContextMenuBuilder`.
   - Replaced raw sequential capture timer with `QPointer<QTimer>`, wired `Capture/*` interval/max-frames/mode/store-in-media-folder settings, and added `configureSequentialCapture()` and `toggleAudioRecording()` (`Shift+G`).
3. **Wave 3 — Preferences, Drag-Drop/`Ctrl+V`, `OpenUrlDialog`, Tray & Global Media Hotkeys:**
   - `JonakiApplication::init()` loads config early so `General/MultipleInstances` governs `SingleInstanceGuard`; added `General/TrayBehavior` minimize/close-to-tray handling, `OSD/HideDelayMs` idle delay wiring, `Seekbar/*` visibility toggles in `PlaybackPreferencesPage` & `BottomControlBar`, and expanded Mouse Wheel actions (`Zoom`, `Playback Speed`).
   - `PlatformWindowHelper::setGlobalMediaHotkeys()` registers/unregisters Win32 `RegisterHotKey` (`WM_HOTKEY`) for `VK_MEDIA_*` keys.
   - `UrlValidator::isOpenableStreamUrl()` adds `ftp/ftps/dav/davs/udp/rtp/smb`; `OpenUrlDialog` adds collapsible HTTP `User-Agent`/`Referer`/`Headers` fields and flushes config on close; `MainWindow` supports subtitle drops, URL text drops, multi-file auto-play on drop, and `Ctrl+V` clipboard playback.
4. **Wave 4 — Multi-Format Playlists, `ControlBoxDialog`, `MediaInfoDialog`, `SubtitleBrowserDialog` & Window Actions:**
   - Added `.pls`, `.asx`/`.wax`, and `.wpl`/`.zpl` playlist parsers to `PlaylistController`, multi-file `getOpenFileNames()` in `MainWindow::openFileDialog()`, and Trash (`Shift+Del`), Rename on Disk, Copy/Paste (`Ctrl+C`/`Ctrl+V`), and `"Play in New Instance"` in `PlaylistDrawer`.
   - Completed `ControlBoxDialog` tabs (Video Flip H/V + Stretch Reset + Extend/Crop + 3D; Audio PreAmp + Pitch Correction; Subtitles Bold/Italic/Opaque + track selectors; Playback Prev/Next Chapter + fine A-B loop shift + Auto-Skip toggle).
   - Enhanced `MediaInfoDialog` with HDR colorimetry, audio layout, active filters/shaders, 1s auto-refresh toggle, and `.txt` export; added `Save (Alt+S)` and `Save as Video Name` in `SubtitleBrowserDialog`; added `CycleSecondarySubtitle` (`Alt+Shift+L`), fixed `snapWindowToScale()` to use `getVideoDisplayDimensions()`, fixed `showPlaybackInfoOsd()` title fallback, and added `ShowShortInfoOsd` (`Shift+Tab`, mapped with `Qt::Key_Backtab`) plus `WindowCenter`/`WindowSizeGrow`/`WindowSizeShrink`.
5. **Wave 5 — Empirical Verification Results:**
   - Clean build (`cmake --build build -j 4`): `169/169` targets built and linked (exit code `0`).
   - `ctest --test-dir build --output-on-failure`: `23/23` test targets passed (`100%` pass in `92.76s`), including new Round-4 assertions in `SettingsTest`, `PlaylistTest`, and `AppVisualRegressionTest`.
   - `python tools\validate_linux_assets.py` and `python tools\validate_workflows.py`: all checks passed (exit code `0`).
   - Platform macro check (`src/`): only `src/platform/` and `main.cpp:8` (`<windows.h>`) reference platform headers/macros.
