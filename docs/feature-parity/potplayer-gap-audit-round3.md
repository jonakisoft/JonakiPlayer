# PotPlayer vs. JonakiPlayer — Round-3 Empirical Gap Audit & Closure Plan

> **Date:** 2026-12-14  
> **Baseline:** v0.1.3 (Post-Round-2 Waves 1–4 & Transparent Logo Rebuild)  
> **Methodology:** Direct source inspection of `src/`, `resources/`, `CMakeLists.txt`, and PotPlayer reference (`C:\Program Files\DAUM\PotPlayer\`, `CmdLine64.txt`, `Menus\SimpleMenu.xml`, `resources/reference/menu_hierarchy.json`).

---

## Part 1: Empirical Round-3 Gap Inventory

### 1.1 Critical Data-Integrity & Startup Bugs (`P0`)
1. **Resume position never saved on window close (`MainWindow.cpp`, `MpvPlaybackEngine.cpp`):**
   - `MainWindow::closeEvent()` clears engine callbacks (`m_engine->setOnStateChanged(nullptr)`) and `MpvPlaybackEngine::shutdown()` sets `m_shuttingDown = true` before stopping, suppressing `PlaylistController::syncWithEngine()`'s `PlaybackState::Stopped` persistence to SQLite `MediaInfo.sdb`.
2. **Numeric hotkeys (`0`–`9`) lost on restart (`SettingsManager.cpp`):**
   - `SettingsManager::loadFromFile()` eagerly parses `"0"`/`"1"` as `bool` and `"2"`..`"9"` as `int`, while `SettingsManager::getString()` returns `defaultValue` when `!holds_alternative<std::string>`, silently dropping user hotkeys bound to `0`–`9` (e.g. `window.custom_size`, `window.scale_05x`–`20x`).
3. **Secondary-instance CLI forwarding & post-load race (`JonakiApplication.cpp`):**
   - `handleForwardedArguments()` only handles `/add` + first positional path, dropping `/insert`, `/seek=`, `/sub=`, `/aud=`, `/user_agent=`, `/referer=`, `/headers=`, `/title=`, `/volume=`, `/sort`, `/randomize`, `/clipboard`, `/autoplay`, `/filedlg`, `/folderdlg`, `/urldlg`.
   - `init()` calls synchronous `loadExternalSubtitle()`, `loadExternalAudio()`, and `seek()` immediately after async `loadMedia()`, racing with `MPV_EVENT_FILE_LOADED` and `AutoResume`.
4. **`Window/Opacity` & `Window/OnTop` 4-mode persistence (`MainWindow.cpp`, `ContextMenuBuilder.cpp`):**
   - `Window/Opacity` resets on restart; `Window/OnTop` only supports binary toggle rather than PotPlayer's `Never` / `Always` / `While Playing` / `While Playing Fullscreen`.

### 1.2 Unwired Preferences, Capture & Performance Gaps (`P1`)
5. **`Video/CorrectAspectOnCapture` is a no-op (`FrameCaptureHelper.cpp`):**
   - Both branches of the conditional set `effectiveMode = CaptureMode::Video`; anamorphic/aspect-overridden video captures do not respect display aspect vs raw storage pixel dimensions.
6. **`Filter/VideoDecoderPriority` & `Filter/AudioDecoderEngine` partial/unwired (`MainWindow.cpp`, `FilterControlPreferencesPage.cpp`):**
   - `VideoDecoderPriority` only checks `"Software"` and ignores `D3D11VA`, `DXVA2`, `VA-API`, `NVDEC`; `AudioDecoderEngine` is completely unwired and displays Windows-only labels on Linux.
7. **`General/StoreIniFile`, `Skin/DarkMode`, `Mouse/MiddleClick`, `OSD/ShowPlaybackTime`, Seekbar wheel (`GeneralPreferencesPage.cpp`, `ThemeManager.cpp`, `MainWindow.cpp`, `BottomControlBar.cpp`):**
   - `StoreIniFile` does not migrate/manage `<appDir>/JonakiPlayer.ini` when writable and unlocked; `Skin/DarkMode` has no effect on palette when `classic_navy`/`.dsf` is active; `Mouse/MiddleClick` lacks a Preferences combo box and `Mute`/`Playlist`/`ControlBox`/`BossKey`/`Capture` actions; dragging the seekbar omits OSD timestamp feedback; wheel seeks on `BottomControlBar` hardcode `+/-5s` instead of `Playback/ShortJumpSec`.
8. **`createThumbnailSheet()` (`Alt+N`) & `ThumbnailExtractor` block the GUI thread (`MainWindow.cpp`, `ThumbnailExtractor.cpp`):**
   - Opens/seeks/closes FFmpeg `AVFormatContext` 16 times synchronously on the main thread during contact-sheet creation, and re-opens `AVFormatContext` on every hover thumbnail bucket.

### 1.3 `ContextMenuBuilder`, Subtitle, Video & Audio Parity Gaps (`P1`–`P2`)
9. **`ContextMenuBuilder` drift & hardcoded shortcut labels (`ContextMenuBuilder.cpp`):**
   - `Speed Faster/Slower`, `Audio Sync`, `Subtitle Sync`, `Aspect Ratio`, and `Deinterlacing` do not call `syncControlBox()`; Speed actions lack OSD; shortcut suffixes are hardcoded instead of reflecting `ActionManager::effectiveHotkey(...)` (and contradict `ActionManager` on `Numpad +` vs `+` and `Numpad 5` reset); `Video Transform` lacks Compress H/V (`-10%`); `A-B Repeat` omits Clear A/B & +/-0.1s fine shift.
10. **Subtitle engine gaps (`MpvPlaybackEngine.cpp`, `SubtitleBrowserDialog.cpp`, `SubtitlePreferencesPage.cpp`, `ActionManager.cpp`):**
    - Missing `sub-codepage` (UTF-8 / Auto / CP1252 / CP949 / CP932 / GBK / Big5 / CP1251 / CP1256) in both `mpv` and `SubtitleBrowserDialog`; missing `sub-ass-override` (`no`/`yes`/`force`/`scale`); missing live hotkeys for subtitle vertical position (`Alt+Up`/`Alt+Down`), reset (`Alt+Home`), size (`Alt+PgUp`/`Alt+PgDn`), bold (`Alt+B`); missing FPS conversion (`23.976 <-> 25 <-> 29.97`) and subtitle append/merge in `SubtitleBrowserDialog`.
11. **Video & Window sizing gaps (`MpvPlaybackEngine.cpp`, `VideoPreferencesPage.cpp`, `ActionManager.cpp`, `MainWindow.cpp`):**
    - Missing `Extend / Crop` presets (`Ctrl+Q`), `Bottom Margin` for subtitles in black bars (`Ctrl+Alt+B`), `3D Stereoscopic Mode` (`J`), HDR `tone-mapping` / `target-peak` / `icc-profile-auto` preferences, `Stretch H/V` vs `Pan` hotkeys, and window size presets (`Minimum`, `Maximum`, `Maximize to Desktop`, `Fit to Video AR`).
12. **Audio output parity (`MpvPlaybackEngine.cpp`, `ContextMenuBuilder.cpp`):**
    - Missing `PreAmp` gain boost (`af=volume`), `Pitch Correction` quick toggle (`audio-pitch-correction`), and `Output Sample Rate / Format` selector (`audio-samplerate`, `audio-format`).

### 1.4 Skin Rendering, Seekbar & Playlist Completeness (`P1`)
13. **`.dsf` skin palette & sprite rendering (`PotPlayerSkinCompiler.cpp`, `BottomControlBar.cpp`, `TitleBarWidget.cpp`):**
    - `PotPlayerSkinCompiler` never extracts theme palette tokens from `Main.png` into `SkinThemeModel::palette`; `BottomControlBar` and `TitleBarWidget` ignore compiled `.dsf` slider/titlebar sprites.
14. **Seekbar `.pbf` bookmark markers (`BottomControlBar.cpp`, `MainWindow.cpp`):**
    - Timeline draws chapters and A-B markers but never draws `.pbf` bookmark markers or refreshes on `H`.
15. **Playlist & media completeness (`PlaylistController.cpp`, `PlaylistDrawer.cpp`, `MainWindow.cpp`):**
    - Supported extension list lacks `mpg`, `mpeg`, `vob`, `m4v`, `3gp`, `ogm`, `rmvb`, `asf`, `divx`, `wma`, `ape`, `ac3`, `dts`, `alac`, `aiff`; `AutoAddSimilarFiles` only runs when the playlist is empty; regular files/folders have `durationMs = 0` breaking Duration column & `Sort By -> Duration`; `PlaylistDrawer` lacks internal drag-and-drop row reordering, `Edit Item Title...`, and `Select All / Invert Selection`.

### 1.5 Cross-Platform `src/platform/` Leaks & Linux MPRIS2 (`P1`)
16. **Missing Linux MPRIS2 D-Bus service:**
    - `Qt6::DBus` (`HAVE_QT_DBUS=1`) is linked in `CMakeLists.txt`, but `org.mpris.MediaPlayer2.Player` is not implemented.
17. **Platform `#ifdef` leaks outside `src/platform/`:**
    - Win32 native event filter (`FramelessWindowHelper.cpp`), `SetForegroundWindow` & process CPU/RSS (`JonakiApplication.cpp`), `startSystemMove` (`TitleBarWidget.cpp`), platform decoder/audio lists (`VideoPreferencesPage.cpp`, `FilterControlPreferencesPage.cpp`), and unused `<windows.h>` includes (`MainWindow.cpp`, `MpvPlaybackEngine.cpp`).

---

## Part 2: 5-Wave Execution Plan

1. **Wave 1 — Core Data Integrity, CLI & Window State (`P0`):**
   - Explicit `PlaylistController::saveCurrentResumePosition()` flush before engine teardown in `MainWindow::closeEvent()` / `closePlayback()`.
   - Preserve numeric strings cleanly in `SettingsManager::getString()`.
   - Unified `ParsedCliArgs` parser + post-`FILE_LOADED` pending `/sub=`, `/aud=`, `/seek=`, `/title=`, `/volume=` dispatch across primary & forwarded instances.
   - Persist `Window/Opacity` and implement 4-mode `Window/OnTop` (`Never`, `Always`, `While Playing`, `While Playing Fullscreen`).
2. **Wave 2 — Preferences Wiring, Capture Aspect & Async Thumbnail Extraction:**
   - Rescale captured video frames according to `Video/CorrectAspectOnCapture`.
   - Wire `Filter/VideoDecoderPriority` & `Filter/AudioDecoderEngine` end-to-end with cross-platform capability queries.
   - Wire `General/StoreIniFile` live migration (when not locked by `portable.flag`), `Skin/DarkMode` palette override, `Mouse/MiddleClick` UI & expanded actions, `OSD/ShowPlaybackTime` on seekbar drag, and `ShortJumpSec` wheel seeks.
   - Async `createThumbnailSheet()` (`QThread` + reusable FFmpeg context + `QProgressDialog` cancellation) and single-context cache in `ThumbnailExtractor`.
3. **Wave 3 — `ContextMenuBuilder`, Subtitle, Video & Audio Parity:**
   - Unify `ContextMenuBuilder` actions with `MainWindow`/`syncControlBox()`, dynamic `ActionManager::effectiveHotkey(...)` suffixes, Compress H/V, and A-B clear/fine-shift entries.
   - Add `sub-codepage`, `sub-ass-override`, live subtitle position/size/bold hotkeys, and `.sub`/`.smi`/`.srt` encoding + FPS scaling + merge in `SubtitleBrowserDialog`.
   - Add `Extend/Crop`, `Bottom Margin`, `3D Stereoscopic`, HDR tone-mapping preferences, `Stretch H/V` vs `Pan` hotkeys, window size presets, and Audio PreAmp / Pitch Correction / Sample Rate.
4. **Wave 4 — `.dsf` Skin Sprites, Bookmark Ticks & Playlist Completeness:**
   - Populate `SkinThemeModel::palette` in `PotPlayerSkinCompiler` and blit valid `.dsf` slider/titlebar sprites in `BottomControlBar` / `TitleBarWidget`.
   - Render `.pbf` bookmark markers on `BottomControlBar` and refresh on bookmark add/toggle.
   - Expand supported media extensions, fix `AutoAddSimilarFiles` per-folder refresh, add async background duration probing, and enable `PlaylistDrawer` drag-reorder, `Edit Item Title...`, and `Select All / Invert Selection`.
5. **Wave 5 — `src/platform/` Isolation, Linux MPRIS2 & Full Verification:**
   - Implement `src/platform/MprisController.*`, extract `PlatformSystemInfo.*`, `PlatformCapabilities` queries, and Win32/Linux native window hooks into `src/platform/PlatformWindowHelper.*`.
   - Remove `#ifdef Q_OS_WIN` / dead `<windows.h>` leaks from UI/app/playback files.
   - Expand unit & visual regression tests, run `cmake --build build -j 4`, `ctest --test-dir build --output-on-failure`, `validate_linux_assets.py`, and `validate_workflows.py`.

---

## Scope Boundaries (Unchanged)
- Out-of-scope hardware/proprietary items excluded per `.gsd/SPEC.md`: optical disc menus (`/dvd`, `/cd`), TV/capture tuners (`/cam`, `/atv`, `/dtv`), Kakao live broadcast rooms (`OUT-01`), adware (`OUT-02`).
- Environment-gated Phase E external checks (native Linux Wayland/X11 desktop validation, remote GitHub Actions CI run inspection, 2-hour continuous soak test) remain external gates.

---

## Part 3: Execution Summary (Waves 1–5 Completed)

- **Wave 1 (Core Data Integrity, CLI & Window State):**
  - Added `PlaylistController::saveCurrentResumePosition()` and invoked it in `MainWindow::closeEvent()` and `MainWindow::closePlayback()` before clearing engine listeners / shutting down libmpv.
  - Updated `SettingsManager::getString()` to round-trip `bool`/`int`/`double` INI tokens so `0`–`9` custom hotkeys persist across restarts.
  - Unified CLI parsing via `ParsedCliArgs` for both `JonakiApplication::init()` and `handleForwardedArguments()` (`/add`, `/insert`, `/same`, `/sub=`, `/aud=`, `/seek=`, `config=`, HTTP headers, etc.), plus `MpvPlaybackEngine` pending seek/external-track queuing applied deterministically on `MPV_EVENT_FILE_LOADED`.
  - Persisted `Window/Opacity` and implemented 4-mode `Window/OnTop` (`Never`, `Always`, `While Playing`, `While Playing in Fullscreen`).
- **Wave 2 (Preferences, Capture Aspect & Async Performance):**
  - Implemented `MpvPlaybackEngine::getVideoDisplayDimensions()` and `applyAspectCorrectionIfNeeded()` in `FrameCaptureHelper` (file + clipboard capture) for `Video/CorrectAspectOnCapture`.
  - Wired `Filter/VideoDecoderPriority` (`d3d11va`, `dxva2`, `vaapi`, `nvdec`, `no`, `auto-safe`) and cross-platform `Filter/AudioDecoderEngine` (`Auto`, `Float32`, `S/PDIF Bitstream`).
  - Wired `General/StoreIniFile` portable INI sync when unlocked, `Skin/DarkMode` Qt `QStyleHints` color scheme sync, `Mouse/MiddleClick` UI + expanded actions, `OSD/ShowPlaybackTime` on seekbar drag, and `BottomControlBar` wheel seek step (`Playback/ShortJumpSec`).
  - Converted `createThumbnailSheet()` (`Alt+N`) to non-blocking background `std::thread` with `QProgressDialog` cancellation + `ThumbnailExtractor` single-context FFmpeg session reuse.
- **Wave 3 (`ContextMenuBuilder`, Subtitles, Video & Audio Parity):**
  - Added dynamic `fmtAct()` shortcut formatting in `ContextMenuBuilder`, routed Speed/Sync/Aspect/Deinterlacing consistently through `MainWindow` OSD + `syncControlBox()`, and added Compress H/V, A-B Clear & Fine Shift +/-0.1s.
  - Added `sub-codepage`, `sub-ass-override`, live subtitle position/size/bold/bottom-margin hotkeys (`Alt+Up/Down/Home/PgUp/PgDn/B`, `Ctrl+Alt+B`), and encoding selector + FPS converter + Append/Merge in `SubtitleBrowserDialog`.
  - Added `Extend / Crop` presets (`Ctrl+Q`), `3D Stereoscopic Mode` (`J`), HDR `tone-mapping`/`target-peak`/`icc-profile-auto`, `Stretch H/V` (`Ctrl+Num+2/4/6/8`), window size presets (`` ` ``, `5`, `6`, `8`), `PreAmp` gain (`af=volume`), `Pitch Correction`, and `Output Sample Rate`.
- **Wave 4 (`.dsf` Skin Sprites, Bookmark Ticks & Playlist Completeness):**
  - Extracted `.dsf` skin palette tokens in `PotPlayerSkinCompiler` and blitted compiled `.dsf` titlebar/slider/thumb sprites in `TitleBarWidget` and `BottomControlBar`.
  - Added `.pbf` bookmark diamond markers on `BottomControlBar` synced via `MainWindow::refreshBookmarkMarkers()`.
  - Expanded supported playlist extensions (`mpg`, `mpeg`, `vob`, `m4v`, `3gp`, `ogm`, `rmvb`, `asf`, `divx`, `wma`, `ape`, `ac3`, `dts`, `alac`, `aiff`, `mka`), fixed `AutoAddSimilarFiles` deduplicated per-folder scan, added background FFmpeg duration probing (`probeMissingDurationsAsync()`), and added `Edit Item Title...`, `Move to Top/Bottom` (`Ctrl+Up/Down`), `Select All`, `Invert Selection`, and `Remove Duplicates` in `PlaylistDrawer`.
- **Wave 5 (`src/platform/` Isolation & Linux MPRIS2):**
  - Implemented `src/platform/MprisController.*` (`org.mpris.MediaPlayer2` / `Player` D-Bus service under `__linux__ && HAVE_QT_DBUS`), `src/platform/PlatformSystemInfo.*`, and `PlatformWindowHelper::handleFramelessNativeEvent()` / `startSystemMove()`, removing `#ifdef Q_OS_WIN`/`_WIN32`/`Q_OS_LINUX` leaks from `JonakiApplication.cpp`, `FramelessWindowHelper.cpp`, `TitleBarWidget.cpp`, `MainWindow.cpp`, `MpvPlaybackEngine.cpp`, `VideoPreferencesPage.cpp`, and `FilterControlPreferencesPage.cpp`.

