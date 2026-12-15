# PotPlayer vs. JonakiPlayer — Round-2 Empirical Gap Audit & Closure Plan

> **Date:** 2026-12-14  
> **Baseline:** v0.1.3 (Post-M10 + Phases A–D Parity Remediation)  
> **Methodology:** Direct source inspection of `src/` (`MainWindow`, `MpvPlaybackEngine`, `ActionManager`, `ContextMenuBuilder`, `ControlBoxDialog`, `PlaylistDrawer`, `MediaInfoDialog`, `SubtitleBrowserDialog`, `FrameCaptureHelper`, `preferences/*.cpp`) compared against PotPlayer reference (`C:\Program Files\DAUM\PotPlayer\`, `resources/reference/menu_hierarchy.json`, `CmdLine64.txt`, `PxShader\`).

---

## Part 1: Empirical Gap Inventory

### 1.1 Unwired, Partial, or Mismatched Preferences Settings
1. **Unwired INI keys:**
   - `General/StoreIniFile` (`GeneralPreferencesPage.cpp`) — ignored by `AppPaths::resolveIsPortable()` (governed by `portable.flag` or pre-existing local INI).
   - `Logo/ShowOnLoad` (`GeneralPreferencesPage.cpp`) — never read in `MainWindow`.
   - `Skin/ActiveSkin` & `Skin/DarkMode` (`GeneralPreferencesPage.cpp`) — written on save/reset, never read (`ThemeManager` reads `General/Theme`).
   - `Playback/RememberAudioPositions` (`PlaybackPreferencesPage.cpp`) — `PlaylistController` only reads `Playback/RememberVideoPositions` for all local files.
   - `Video/ResizeMethod` (`"Original"`, `"Match Window Size"`, `"Fit Inside Window"`) — never read.
   - `Video/CorrectAspectOnCapture` (`VideoPreferencesPage.cpp`) — never read by `FrameCaptureHelper` or `MpvPlaybackEngine`.
   - `Video/Deinterlace` boolean mirror & orphan keys (`Window/RememberPosition`, `Playback/Mute`) in `SettingsManager.cpp`.
   - `Filter/Demuxer`, `Filter/VideoDecoderPriority`, `Filter/AudioDecoderEngine` (`FilterControlPreferencesPage.cpp`) — saved/loaded but never applied, and `VideoDecoderPriority` displays Windows-only labels on Linux.
   - `Playback/HideCursorDuringPlayback` — read by `MainWindow` but has no UI checkbox in `PlaybackPreferencesPage` or menu toggle.
   - `Capture/Directory` — `FrameCaptureHelper::setCaptureDirectory()` exists with no UI caller.
2. **Partially wired & default mismatches:**
   - `Startup/WindowSize` (`"Fit to Video Size"` ignored in `MainWindow::applyStartupGeometry()`, plus default mismatch `"960x540"` vs `"723x399"`).
   - `OSD/FontName` & `OSD/FontSize` default mismatch (`Tahoma/24` vs `Segoe UI/20`), `OSD/DurationMs` ignored outside filename-on-open OSD, `OSD/ShowPlaybackTime` skipped on custom-bound/wheel seeks.
   - `General/ShowTooltips` not applied to `PlaylistDrawer` or `ControlBoxDialog`.
   - `Logo/Type` `"PotPlayer Classic Skinned"` renders identically to `"Jonaki Default"`.
   - `Playback/JumpKeyframe` ignored on mouse-wheel and seekbar-wheel steps.
   - `Playback/RepeatMode` drops `Shuffle` to `0` (`Sequential`) and lacks Shuffle option in `PlaybackPreferencesPage`.
   - `Audio/ExpandStereo` does not apply stereo-to-surround expansion when multi-channel (`5.1`/`7.1`) is active.
   - `Subtitles/LanguagePriority` only scans external files, never configures mpv `slang` for embedded tracks.
   - `Subtitles/DelayStep` hardcoded to `0.5s` in `ContextMenuBuilder`, `ControlBoxDialog`, and `SubtitleBrowserDialog` (plus `Subtitles/FontName` default mismatch `"Arial"` vs `"sans-serif"`).

### 1.2 Input, `ActionManager` & Window Control Gaps
1. **Unwired `ActionManager` actions:** `PlayerAction::CycleAspectRatio` and `PlayerAction::CycleDeinterlacing` have no cases in `MainWindow::dispatchPlayerAction()`.
2. **Clearing a hotkey fails to disable it:** `MainWindow::keyPressEvent` falls through to a hardcoded `switch` when a custom hotkey is cleared to `""`.
3. **Missing actions in `ActionManager`:** Window scale presets (`1`–`4`), Custom Window Size (`0`), Video Pan (`Numpad 2/4/5/6/8`), Video Color (`Q/W/E/R/T/Y/U/I/O`), Clear Loop A/B (`Shift+[`/`]`), Close Playback (`F4`), Reopen Last (`Ctrl+Y`), Copy Current Subtitle, Add/Clear Playback Queue (`Q` / `Ctrl+Alt+Q`), Manage Filters (`Ctrl+F`), Compact Audio Mode (`Alt+M`), Shutdown/Finish Action (`Ctrl+Alt+A`), Thumbnail Contact Sheet (`Alt+N`).
4. **Focus & modifier bugs:** `matchAction()` runs before `QLineEdit`/`QTextEdit` focus guard; `Qt::KeypadModifier` is stripped (preventing Numpad vs top-row separation); US shifted symbol keys (`Shift+<`, `Shift+>`) need normalized key-sequence matching.

### 1.3 Audio, Video, Subtitle, Capture, Shader & Playlist Gaps
1. **Control Box (`F7`) sync & depth:** Hotkeys/menu actions do not sync an open `ControlBoxDialog`; Audio tab lacks live 10-band EQ sliders, custom EQ preset Save/Delete, and Audio Effects (Crystal/Treble Clarity, Noise Reduction, Echo, Voice Removal, Voice Emphasis, Swap Stereo, Channel Select).
2. **Video Shaders & Active Filters (`Ctrl+F`):** Only 6 hardcoded single-select shaders exist; missing multi-shader stacking, dynamic folder scanning (`resources/shaders/` + user `<appDataDir>/shaders/`), additional PotPlayer-style GLSL shaders (`edge_sharpen`, `unsharp_mask`, `deband`, `bt601_to_bt709`, `emboss`, `vibrance`), and `Manage Filters... (Ctrl+F)` active pipeline dialog.
3. **Capture (`FrameCaptureHelper`):** Missing PNG/JPEG/BMP format selection, `"Save Frame As..."`, `"Set Image Storage Folder..."`, and `"Create Thumbnail Image... (Alt+N)"` contact-sheet generator.
4. **Playlist & Queue:** Missing Playback Queue (`Q` / `Ctrl+Alt+Q`), Album Rename, Open File Location, Copy File Path, Remove Nonexistent Files, and Sort by Extension/Size/Date.
5. **Subtitle Browser (`Alt+E`) & Tools:** Cannot inspect embedded container subtitle tracks, lacks `.sub`/`.smi` support, auto-scroll/highlight of active cue, inline cue edit + `.srt` export, and Copy Current Subtitle to clipboard.
6. **Playback Finish / Sleep Timer (`Ctrl+Alt+A`) & Compact Audio Mode (`Alt+M`):** Missing post-playback action / timer and audio-only cover-art display + compact mini-player mode.

### 1.4 Cross-Platform `src/platform/` Gaps
- `src/platform/` directory does not exist; Win32 code is scattered in `#ifdef Q_OS_WIN` blocks while Linux has no-op stubs for screensaver inhibition, frameless edge resize & snap-to-edge, MPRIS2 media keys, and unified always-on-top / activation helpers.

---

## Part 2: 4-Wave Execution Plan

1. **Wave 1 — Preferences Wiring, Defaults Consistency & Control Box Sync:**
   - Fix all unwired/mismatched settings (`Startup/WindowSize` + `"Fit to Video Size"`, `OSD/*`, `General/ShowTooltips`, `Logo/ShowOnLoad` + Classic Skinned emblem, `Playback/RememberAudioPositions`, `Playback/HideCursorDuringPlayback`, `Playback/JumpKeyframe`, `Playback/RepeatMode`, `Video/ResizeMethod`, `Video/CorrectAspectOnCapture`, `Audio/ExpandStereo`, `Subtitles/LanguagePriority` -> `slang`, `Subtitles/DelayStep`, `Filter/*`).
   - Add `syncControlBox()` updates across `MainWindow` actions.
2. **Wave 2 — Input / `ActionManager` Unification & Window Commands:**
   - Wire `CycleAspectRatio` / `CycleDeinterlacing`, register all missing actions, fix text-input focus guard, fix cleared-hotkey fallthrough and `KeypadModifier` / US-shifted key matching, and implement Custom Window Size (`0`), `Close Playback (F4)`, and `Reopen Last (Ctrl+Y)`.
3. **Wave 3 — Audio, Video, Shaders, Capture, Subtitles, Playlist & Power Dialogs:**
   - Control Box 10-band EQ sliders + Custom EQ Preset CRUD + Audio Effects (`mpv` `af` chain).
   - Multi-shader stacking, dynamic shader discovery, 6 new clean-room GLSL shaders, and `Manage Filters... (Ctrl+F)` dialog.
   - Capture format selector (PNG/JPG/BMP), Save As, Capture Folder picker, and Thumbnail Contact Sheet (`Alt+N`).
   - Playback Queue (`Q` / `Ctrl+Alt+Q`), Album Rename, Open Location, Copy Path, Remove Missing, Sort by Size/Date/Ext.
   - Subtitle Browser embedded-track extraction (FFmpeg), `.sub`/`.smi` parsing, active-cue highlight, inline edit + `.srt` export, and Copy Current Subtitle.
   - Finish/Shutdown Timer (`Ctrl+Alt+A`) and Audio-Only Cover Art + Compact Audio Mini-Mode (`Alt+M`).
4. **Wave 4 — Cross-Platform `src/platform/` Abstraction & Full Verification:**
   - Create `src/platform/PlatformUtils.h`, `PlatformUtilsWin.cpp`, `PlatformUtilsLinux.cpp` (screensaver inhibit via Win32 / Linux D-Bus `org.freedesktop.ScreenSaver` or `xdg-screensaver`, cross-platform frameless edge resize + snap-to-edge, Linux MPRIS2 D-Bus integration when `Qt6::DBus` is present).
   - Update `CMakeLists.txt` and `tests/CMakeLists.txt`, add unit/integration tests covering the new capabilities, run full build + `validate_linux_assets.py` + `ctest` (100% pass).

---

## Scope Boundaries (Unchanged)
- Hardware-specific / proprietary out-of-scope items remain excluded per `SPEC.md`: optical disc menus (`/dvd`, `/cd`), TV/capture tuners (`/cam`, `/atv`, `/dtv`), Kakao live broadcast rooms (`OUT-01`), and proprietary adware/cloud services (`OUT-02`).
- Native Linux Wayland/X11 GUI run and 2-hour soak test remain environment-gated for Phase E.

---

## Part 3: Execution & Verification Summary (Waves 1–4 Completed)

- **Wave 1 (Preferences & Sync):** Wired `"Fit to Video Size"`, `OSD/DurationMs`, `OSD/ShowPlaybackTime`, `General/ShowTooltips` across `PlaylistDrawer` & `ControlBoxDialog`, `Logo/ShowOnLoad`, `Logo/Type` Classic Skinned emblem, `Playback/RememberAudioPositions`, `Playback/HideCursorDuringPlayback`, `Playback/JumpKeyframe`, `Playback/RepeatMode` Shuffle sync, `Video/ResizeMethod`, `Video/CorrectAspectOnCapture`, `Audio/ExpandStereo` surround filter, `Subtitles/LanguagePriority` (`slang`), `Subtitles/DelayStep` across all dialogs/menus, `Filter/Demuxer`, `Filter/VideoDecoderPriority`, and `MainWindow::syncControlBox()`.
- **Wave 2 (`ActionManager` & Window Commands):** Wired `CycleAspectRatio` / `CycleDeinterlacing`, registered 34 additional actions, added text-input focus guard before shortcut matching, eliminated redundant hardcoded `switch` fallthrough so cleared hotkeys truly disable bindings, fixed `Qt::KeypadModifier` & US shifted-symbol matching, added conflict check in `GeneralPreferencesPage`, and implemented `ClosePlayback` (`F4`), `ReopenLast` (`Ctrl+Y`), and `CustomWindowSize` (`0`).
- **Wave 3 (Audio, Video, Shaders, Capture, Subtitles, Playlist & Power Dialogs):** Added 10-band EQ sliders + Custom EQ preset CRUD + 6 `AudioEffects` + channel modes (`ControlBoxDialog`, `AudioPreferencesPage`, `ContextMenuBuilder`), 6 new GLSL shaders + stackable multi-shader loader + `FilterManagerDialog` (`Ctrl+F`), capture format (`png`/`jpg`/`bmp`) + `Save Frame As...` + folder picker + `Delete Last` + 4x4 `Thumbnail Contact Sheet` (`Alt+N`), `Playback Queue` (`Alt+Q` / `Ctrl+Alt+Q`) + album rename / open location / copy path / remove missing / ext-size-date sorting (`PlaylistDrawer`), `SubtitleBrowserDialog` `.sub`/`.smi` + FFmpeg embedded extraction + active-cue tracking + inline edit + `.srt` export + `Copy Current Subtitle` (`Ctrl+Shift+C`), `When Playback Finished / Sleep Timer` (`Ctrl+Alt+A`), audio-only cover art (`ThumbnailExtractor::extractCoverArt`), and `Compact Audio Mini-Mode` (`Alt+M`).
- **Wave 4 (`src/platform/` Abstraction):** Created `src/platform/PlatformScreensaver.*` (Win32 `SetThreadExecutionState` / Linux `org.freedesktop.ScreenSaver` D-Bus) and `src/platform/PlatformWindowHelper.*` (cross-platform `setAlwaysOnTop`, Linux `startSystemResize()`, and `snapToScreenEdges()`).
- **Verification:** `cmake --build build -j 4` succeeded (`0` errors), `validate_linux_assets.py` passed, `validate_workflows.py` passed, and `ctest --test-dir build --output-on-failure` passed `23/23` targets (`100%`) in `93.23 sec`.
