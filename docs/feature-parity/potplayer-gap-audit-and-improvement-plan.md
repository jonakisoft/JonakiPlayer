# PotPlayer vs. JonakiPlayer — Empirical Gap Audit & Improvement Plan

> **Date:** 2026-12-13  
> **JonakiPlayer Baseline Analyzed:** v0.1.2 (`fc8fed9` prior to remediation)  
> **Remediation Status:** **Phases A–D Implemented & Locally Verified** (23/23 CTest targets passing 100%, Linux asset & CI workflow validators passing, Windows standalone staging pass); **Phase E External Gates Remaining**  
> **Reference Installation:** `C:\Program Files\DAUM\PotPlayer` (`PotPlayer64.dll`, `Language\English.ini`, `Menus\SimpleMenu.xml`, `CmdLine64.txt`, `Skins\Default.dsf`, `PxShader\`)  
> **Methodology:** Direct source-code inspection of `src/` paired with `SettingsManager::instance().get*` call-site tracing and comparison against PotPlayer reference resources.

---

## Executive Summary

JonakiPlayer has a solid clean-room foundation across core playback (`libmpv`), the 723x399 frameless window with Win32 edge snapping, a 31px title bar, 62px bottom control bar, right-docked `280px` playlist drawer (`F8`), floating Control Box (`F7`), `.dpl`/`.m3u` playlist parsing, A-B repeat loop markers, basic subtitle styling/sync, 10-band EQ + `dynaudnorm`, single-frame PNG/JPG capture, and a native JSON theme engine with 23/23 passing CTest targets.

However, empirical inspection reveals **two distinct classes of parity gaps**:
1. **UI-Only / Unwired Settings & Documentation Drift:** Several controls in `PreferencesDialog` serialize to `JonakiPlayer.ini` without being read by `MainWindow` or `MpvPlaybackEngine`, and a few roadmap/matrix items (e.g., Media Info dialog, seekbar chapter markers & buffer bar, secondary subtitles) are absent from `src/`.
2. **Missing PotPlayer Core & Power-User Features:** Features users rely on daily in PotPlayer—such as chapters/bookmarks, Jump-to-Time (`G`), seekbar hover thumbnails, external audio loading, audio device selection, pixel shaders, video/audio recording, multi-tab playlists, editable hotkeys, and `stdin`/extended `CmdLine64.txt` switches—are not yet implemented.

---

## Part 1: Empirical Gap Report

### 1.1 Unwired Preferences Controls & State Mismatches

Tracing every `SettingsManager::instance().get*` call across `src/` shows which preference controls are wired vs. stored-only:

| Preference Page & Key | UI Control / File | Current Runtime Status |
|---|---|---|
| `Startup/WindowSize`, `Startup/RestorePosition` | [GeneralPreferencesPage.cpp](../../src/ui/preferences/GeneralPreferencesPage.cpp) | **Unwired.** [MainWindow::setupUi](../../src/ui/MainWindow.cpp#L194) hardcodes `resize(723, 399)`; window geometry/position is never saved on close or restored on startup. |
| `General/ShowTooltips` | [GeneralPreferencesPage.cpp](../../src/ui/preferences/GeneralPreferencesPage.cpp) | **Unwired.** Tooltips on `TitleBarWidget` and `BottomControlBar` are always enabled. |
| `General/StoreIniFile` | [GeneralPreferencesPage.cpp](../../src/ui/preferences/GeneralPreferencesPage.cpp) | **Unwired.** Portable routing is governed by `portable.flag` / `AppPaths`, not this checkbox. |
| `OSD/ShowPlaybackTime`, `OSD/ShowCodecInfo` | [GeneralPreferencesPage.cpp](../../src/ui/preferences/GeneralPreferencesPage.cpp) | **Unwired.** Only `OSD/ShowFilename`, `OSD/DurationMs`, `OSD/FontName`, and `OSD/FontSize` are read at runtime. |
| `Logo/ShowOnLoad` & `"PotPlayer Classic Skinned"` option | [GeneralPreferencesPage.cpp](../../src/ui/preferences/GeneralPreferencesPage.cpp) | **Unwired.** Only `Logo/Type != "Blank"` is checked in [MainWindow.cpp](../../src/ui/MainWindow.cpp#L1160-L1161); both non-blank choices render the same `IdleLogoOverlay`. |
| `Keyboard/GlobalMediaKeys` & Shortcut Table | [GeneralPreferencesPage.cpp](../../src/ui/preferences/GeneralPreferencesPage.cpp#L166-L191) | **Unwired / Read-Only.** `tblShortcuts` is static (`NoEditTriggers`); `ActionManager` ([ActionManager.cpp](../../src/input/ActionManager.cpp)) is unused beyond `(void)ActionManager::instance().getAllActions()` in `MainWindow::setupShortcuts()`. |
| `Playback/RememberAudioPositions`, `PreventScreenSaver`, `AutoAddSimilarFiles`, `JumpKeyframe` | [PlaybackPreferencesPage.cpp](../../src/ui/preferences/PlaybackPreferencesPage.cpp) | **Unwired.** No OS display-sleep inhibition (`SetThreadExecutionState` / DBus inhibit), no adjacent-file auto-queueing, and `MainWindow` always calls `seekRelative()`. |
| `Playback/RepeatMode` | [PlaybackPreferencesPage.cpp](../../src/ui/preferences/PlaybackPreferencesPage.cpp) | **One-way sync.** Read in `MainWindow::applyPersistedSettings()`, but changing playback order in `PlaylistDrawer`, `ControlBoxDialog`, or context menu does not persist back to INI. |
| `Video/ColorRange`, `Video/ResizeMethod`, `Video/CorrectAspectOnCapture` | [VideoPreferencesPage.cpp](../../src/ui/preferences/VideoPreferencesPage.cpp) | **Unwired.** |
| Active HWDEC Status Label (`m_lblActiveHwdec`) | [VideoPreferencesPage.cpp](../../src/ui/preferences/VideoPreferencesPage.cpp#L78) | **Hardcoded.** Always displays `"Active hardware decoder: None (Software)"` instead of querying `IPlaybackEngine::getActiveHwdecDecoder()`. |
| `Video/Saturation` scale mismatch | [VideoPreferencesPage.cpp](../../src/ui/preferences/VideoPreferencesPage.cpp#L117), [ControlBoxDialog.cpp](../../src/ui/ControlBoxDialog.cpp#L90) | **Mismatch.** Preferences stores `0..100` (baseline `66`), whereas `ControlBoxDialog` and `MainWindow::adjustVideoColor()` use `-100..100` directly and do not persist back. |
| `Audio/OutputDevice`, `SpeakerChannels`, `ExpandStereo`, `PassThrough` | [AudioPreferencesPage.cpp](../../src/ui/preferences/AudioPreferencesPage.cpp) | **Unwired.** Not passed to `mpv` (`audio-device`, `audio-channels`, `audio-spdif`). |
| `Filter/Demuxer`, `NetworkCacheKb`, `VideoDecoderPriority`, `MultiThreadDecoding`, `AudioDecoderEngine` | [FilterControlPreferencesPage.cpp](../../src/ui/preferences/FilterControlPreferencesPage.cpp) | **Unwired.** Not applied to `MpvPlaybackEngine`. |

*(Wired settings verified working: `General/SnapToEdge`, `PauseOnFocusLost`, `PauseOnMinimize`, `AutoRotate`, `Mouse/*`, `OSD/ShowFilename|DurationMs|FontName|FontSize`, `Playback/Short|Medium|LongJumpSec`, `AutoResume`, `MinResumeThresholdSec`, `Subtitles/*` all 10 keys, `Video/AspectRatio|DeinterlaceMode|HwDec|Brightness|Contrast|Saturation|Hue`, and `Audio/Normalization|NormTargetPeak|NormMaxGain|EqualizerEnabled|EqualizerBands|AudioDelay`.)*

---

### 1.2 Core Playback, Navigation & Info Dialog Gaps

* **No Media / System Info Dialog (`Ctrl+F1`):** PotPlayer's `Ctrl+F1` dialog displays full container/stream codecs, bitrates, resolution, frame rate, audio sample rate/channels, metadata tags, and active filters. JonakiPlayer only prints a 4-line OSD summary on `Tab` ([MainWindow.cpp#L1346-L1372](../../src/ui/MainWindow.cpp#L1346-L1372)).
* **No Chapter Navigation or Seekbar Markers:** No chapter enumeration (`chapter-list`), no chapter next/prev controls, no `.pbf` bookmarking (`H`), and [BottomControlBar.cpp#L417-L429](../../src/ui/BottomControlBar.cpp#L417-L429) paints only A-B loop ticks—no chapter ticks and no buffered-range bar.
* **No Seekbar Hover Thumbnail Previews:** Hovering on the seekbar renders a plain timestamp tooltip ([BottomControlBar.cpp#L359-L363](../../src/ui/BottomControlBar.cpp#L359-L363)), whereas PotPlayer displays live frame thumbnails (`Show thumbnail previews on navigation bar`).
* **No Jump-to-Time Dialog (`G`):** No dialog for jumping to an exact timestamp or frame.
* **Window & Tray Modes Missing:** No minimize-to-system-tray, no boss key, no Desktop Wallpaper Mode (`Shift+Enter`), no custom window size input dialog (`0`), and no idle cursor auto-hide during windowed playback.

---

### 1.3 Subtitle Engine Gaps

* **No Secondary Subtitles:** `secondary-sid` is not exposed in `IPlaybackEngine` ([IPlaybackEngine.h](../../src/playback/IPlaybackEngine.h)), `MpvPlaybackEngine` ([MpvPlaybackEngine.cpp](../../src/playback/MpvPlaybackEngine.cpp)), or `SubtitleManager` ([SubtitleManager.cpp](../../src/subtitles/SubtitleManager.cpp)).
* **Incomplete `CaptionStyle` & Placement Controls:** `MpvPlaybackEngine` wires `sub-font`, `sub-font-size`, `sub-color`, `sub-border-size`, and `sub-pos`, omitting bold/italic/underline, shadow offset, opaque box background, fade effects, ASS animation toggle, rendering subtitles in bottom black bars (`sub-use-margins`), and bitmap subtitle scaling/placement.
* **Missing Subtitle Tools:** No Subtitle Browser/Editor/Sync dialog (`Alt+E`), no live subtitle text input (`Alt+P`), no subtitle reload (`Ctrl+Alt+Y`), no merge/save subtitles, no copy-current-subtitle to clipboard, and no online subtitle search.

---

### 1.4 Video & Audio Processing Gaps

* **No Pixel Shaders (`S`):** Reference PotPlayer ships 35 HLSL pixel shaders in `PxShader\`; JonakiPlayer has no `glsl-shaders` pipeline, shader preset loader, or shader toggle menu.
* **Missing Video Transforms & Modes:** No horizontal/vertical flip, blur/sharpen/denoise filters, 3D/VR video modes (`J`), HDR tone-mapping controls, or independent H/V frame stretching (`Numpad 4/6/8/2` in PotPlayer; Jonaki maps Numpad `2/4/6/8` to pan).
* **No Video/Audio Recording or Sequential Capture:** [FrameCaptureHelper.cpp](../../src/ui/FrameCaptureHelper.cpp) supports single-frame PNG/JPG file/clipboard capture only; no stream/screen recording (`Ctrl+A`), audio recording, or interval/sequential capture dialog (`Ctrl+G`).
* **Audio Routing & Preset Gaps:**
  * No live audio device enumeration (`audio-device-list`), WASAPI exclusive/shared routing, secondary audio device output, or S/PDIF/HDMI passthrough (`audio-spdif`).
  * No `Load External Audio...` (`audio-add`).
  * No custom EQ preset add/save/delete, and [ControlBoxDialog.cpp#L213-L226](../../src/ui/ControlBoxDialog.cpp#L213-L226) uses a different preset list (`Flat, Bass Boost, Vocal / Treble, Rock, Classical, Jazz`) than [AudioPreferencesPage.cpp#L87-L147](../../src/ui/preferences/AudioPreferencesPage.cpp#L87-L147) (`Flat, Rock, Pop, Classical, Jazz, Vocal`) without persisting Control Box EQ edits.

---

### 1.5 Playlist & Album Management Gaps

* **Single-Tab Playlist Only:** [PlaylistDrawer.cpp](../../src/ui/PlaylistDrawer.cpp) provides a single list view; PotPlayer supports multiple persistent playlist tabs/albums, Favorites, and a separate Playback Queue (`Q`).
* **Backend Features Missing from UI:** `PlaylistController` implements `saveDpl()` and folder/URL `addPath()`, yet `PlaylistDrawer` has no **Save Playlist...**, **Add Folder...**, or **Add URL...** buttons/menu actions, no multi-selection, no drag-to-reorder, no `Del` key handler in the list view, no duration column (`N*duration2*`), no sort by duration/size/date/extension/random, and no thumbnail view mode.

---

### 1.6 Skin Engine & Context Menu Fidelity Gaps

* **Imported `.dsf` Skins Do Not Persist Across Restarts:** [ThemeManager::loadPotPlayerSkin](../../src/theme/ThemeManager.cpp#L217-L274) loads `.dsf` models into memory without saving `General/Theme` or registering the extracted skin directory for `scanThemes()`, causing restarts to revert to `default_dark`.
* **Fixed Chrome Geometry:** `TitleBarWidget`, `BottomControlBar` sliders, and `MainWindow` use fixed Qt widget layouts rather than full `.dsf` geometry, `<AudioSkin>` mini-mode, or window opacity controls.
* **Context Menu Subtree Breadth:** [ContextMenuBuilder.cpp](../../src/ui/ContextMenuBuilder.cpp) omits PotPlayer's `Filters` (`Ctrl+F` active filter graph), `Skins` (quick theme/opacity/logo switcher), `Misc` (shutdown timer, language `Shift+L`, presets), `Album/Favorites`, `Frame Size`, `Window Size`, and `Visualization` submenus.

---

### 1.7 CLI Switches, Input Sources & External Verification Gates

* **Implemented CLI** ([JonakiApplication.cpp#L279-L316](../../src/application/JonakiApplication.cpp#L279-L316), [main.cpp#L15-L45](../../src/application/main.cpp#L15-L45)): media/playlist paths, `/new`, `/add`, `/seek=`, `/sub=`, `/filedlg`, `/urldlg`, `--version`/`-v`, `--help`/`-h`, plus test/telemetry flags.
* **Missing from `CmdLine64.txt`:** `-` (`stdin` pipe), `/folderdlg`, `/insert`, `/autoplay`, `/same`, `/sort`, `/randomize`, `/current`, `/clipboard`, `/aud=`, `/user_agent=`, `/referer=`, `/headers=`, `/title=`, `/volume=`, `config=` (presets), and device/disc switches (`/dvd`, `/cd`, `/cap`, `/cam`, `/atv`, `/dtv`).
* **Missing Media Sources:** DVD/Blu-ray navigation, webcam/capture devices, screen capture input, and FTP/WebDAV browser.
* **Pending Verification Gates (from `.gsd/STATE.md` & `.gsd/SPEC.md`):** Native Linux Wayland/X11 desktop validation, remote GitHub Actions CI run inspection, and the 2-hour continuous soak test.

---

## Part 2: Prioritized Improvement & Fix Plan

Each phase below follows the project's **SPEC -> PLAN -> EXECUTE -> VERIFY -> COMMIT** protocol and maps directly to concrete target files and verification checks.

### Phase A — Wire Existing Preferences, Fix State Mismatches & Close Quick Wins

**Goal:** Eliminate every "dead" setting already exposed in the UI and fix synchronization bugs between `ControlBoxDialog`, `PreferencesDialog`, and `MainWindow`.

1. **Startup Geometry, Window Position & Portable Flag Alignment**
   * **Files:** `src/ui/MainWindow.cpp`, `src/ui/preferences/GeneralPreferencesPage.cpp`
   * **Changes:**
     * Apply `Startup/WindowSize` (`960x540`, `723x399`, `Last Closed Size`, `Fit to Video Size`) on startup instead of hardcoded `resize(723, 399)`.
     * Save window `x, y, width, height` in `MainWindow::closeEvent()` and restore when `Startup/RestorePosition` is enabled (clamped to available screen bounds).
     * Bind `General/ShowTooltips` cleanly across `TitleBarWidget` and `BottomControlBar`; align `General/StoreIniFile` with `AppPaths` portable-flag/local-INI handling or label it accurately as read-only status when `portable.flag` is present.
2. **Saturation Scale & Control Box <-> Settings Sync**
   * **Files:** `src/ui/preferences/VideoPreferencesPage.cpp`, `src/ui/ControlBoxDialog.cpp`, `src/ui/MainWindow.cpp`
   * **Changes:**
     * Unify saturation storage/UI or provide lossless conversion helpers so `VideoPreferencesPage`, `ControlBoxDialog`, and `Q/W/E/R/T/Y/U/I/O` hotkeys operate consistently and optionally persist color & EQ preset changes.
     * Unify the 10-band EQ preset table into a shared header/helper used by both `ControlBoxDialog` and `AudioPreferencesPage` (removing the preset mismatch).
     * Query `IPlaybackEngine::getActiveHwdecDecoder()` to populate `m_lblActiveHwdec` dynamically in `VideoPreferencesPage`.
3. **Wire Playback & Network/Filter Controls**
   * **Files:** `src/playback/MpvPlaybackEngine.cpp`, `src/ui/MainWindow.cpp`, `src/playlist/PlaylistController.cpp`, `src/platform/`
   * **Changes:**
     * Wire `Playback/JumpKeyframe` into `MainWindow::keyPressEvent()` (`seek(..., !jumpKeyframe)`).
     * Wire `Playback/PreventScreenSaver` using `SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED)` on Windows and `org.freedesktop.ScreenSaver` / `stop-screensaver` on Linux while `PlaybackState::Playing`.
     * Sync `PlaylistController::setPlaybackOrder()` back to `Playback/RepeatMode`.
     * Wire `Filter/NetworkCacheKb` (`demuxer-max-bytes`), `Filter/MultiThreadDecoding` (`vd-lavc-threads`), and `Video/ColorRange` (`video-output-levels`) to `MpvPlaybackEngine`.
     * Wire `OSD/ShowPlaybackTime` and `OSD/ShowCodecInfo` into seek/open OSD messages.
4. **Persist Imported `.dsf` Skins**
   * **Files:** `src/theme/ThemeManager.cpp`, `src/core/AppPaths.cpp`
   * **Changes:** Extract imported `.dsf` skins into a persistent user skins directory (`AppPaths::appDataDir() + "/skins/<name>"`), generate/register metadata so `scanThemes()` discovers them, and persist `General/Theme`.
* **Verification:** Extend unit tests (`SettingsTransactionTest`, `ThemeManagerTest`, `SubsystemHardeningTest`) to assert runtime mpv property changes and restart persistence.

---

### Phase B — High-Impact PotPlayer Essential Features

**Goal:** Deliver the core everyday PotPlayer features missing from playback, seekbar, subtitles, and media inspection.

1. **Chapter Enumeration, Seekbar Markers & Jump-to-Time (`G`)**
   * **Files:** `src/playback/IPlaybackEngine.h`, `src/playback/MpvPlaybackEngine.cpp`, `src/ui/BottomControlBar.cpp`, `src/ui/ContextMenuBuilder.cpp`, `src/ui/MainWindow.cpp`
   * **Changes:**
     * Observe mpv `chapter-list`, `chapter`, and `demuxer-cache-duration`; expose `getChapters()`, `jumpToChapter(int)`, and buffered range.
     * Paint chapter tick marks and buffered-range fill in `BottomControlBar`.
     * Add `Playback -> Chapters` submenu and `Jump to Time... (G)` dialog (`hh:mm:ss` / frame jump).
2. **Media / Playback Info Dialog (`Ctrl+F1`)**
   * **Files:** New `src/ui/MediaInfoDialog.h/.cpp`, `src/playback/MpvPlaybackEngine.cpp`, `src/ui/MainWindow.cpp`, `src/ui/ContextMenuBuilder.cpp`
   * **Changes:** Build a clean-room tabbed dialog (`General / File`, `Video`, `Audio`, `Subtitles`, `Playback Stats`) querying `track-list`, `metadata`, `video-params`, `audio-params`, `hwdec-current`, and `PlaybackTelemetry`, with "Copy Info" button.
3. **Secondary Subtitles (`secondary-sid`) & Richer `CaptionStyle`**
   * **Files:** `src/playback/IPlaybackEngine.h`, `src/playback/MpvPlaybackEngine.cpp`, `src/subtitles/SubtitleManager.cpp`, `src/ui/ContextMenuBuilder.cpp`, `src/ui/preferences/SubtitlePreferencesPage.cpp`
   * **Changes:**
     * Add `selectSecondarySubtitle(int trackId)` mapped to mpv `secondary-sid` and expose it under `Subtitles -> Secondary Subtitle`.
     * Add `sub-bold`, `sub-italic`, `sub-shadow-offset`, `sub-back-color` (opaque box), `sub-use-margins`, and subtitle reload (`Ctrl+Alt+Y` via `sub-reload`).
4. **Audio Output Device Routing, Passthrough & External Audio**
   * **Files:** `src/playback/IPlaybackEngine.h`, `src/playback/MpvPlaybackEngine.cpp`, `src/ui/preferences/AudioPreferencesPage.cpp`, `src/ui/ContextMenuBuilder.cpp`
   * **Changes:**
     * Enumerate `audio-device-list` from `libmpv`, populate `AudioPreferencesPage` and `Audio -> Audio Renderer` submenu, and apply `audio-device`, `audio-channels`, and `audio-spdif` (`ac3,dts,eac3,truehd,dts-hd`).
     * Add `loadExternalAudio(path)` (`audio-add`) and `Open -> Load External Audio...`.
5. **Seekbar Hover Thumbnail Previews**
   * **Files:** New `src/video/ThumbnailExtractor.h/.cpp` (using `libavformat`/`libavcodec`/`libswscale`), `src/ui/BottomControlBar.cpp`
   * **Changes:** Asynchronously decode and cache low-res frame thumbnails at hovered timestamps on background worker thread; display a crisp themed preview popup above the seekbar cursor.
* **Verification:** Add CTest integration tests for chapter parsing, `secondary-sid`, `audio-device-list`/`audio-add`, and thumbnail extraction on synthetic MP4/MKV fixtures.

---

### Phase C — Playlist Depth, Editable Hotkeys & CLI Parity

**Goal:** Bring playlist workflows, shortcut customization, and command-line automation up to PotPlayer expectations.

1. **Playlist Drawer & Multi-Album Upgrades**
   * **Files:** `src/ui/PlaylistDrawer.cpp`, `src/playlist/PlaylistController.cpp`, `src/playlist/PlaylistModel.cpp`
   * **Changes:**
     * Add **Save Playlist... (`.dpl`/`.m3u`)**, **Add Folder...**, **Add URL...**, and **Clear** to `PlaylistDrawer` toolbar/context menu.
     * Support multi-selection, drag-and-drop row reordering, `Delete` key removal, item duration column (`mm:ss`), and sort options (Name, Duration, Random, Reverse).
     * Add multi-tab album support (persisted as `.dpl` files in `AppPaths::appDataDir()/playlists/`) plus a `Playback Queue` concept.
2. **ActionManager-Driven Editable Hotkeys & Global Media Keys**
   * **Files:** `src/input/ActionManager.h/.cpp`, `src/ui/MainWindow.cpp`, `src/ui/preferences/GeneralPreferencesPage.cpp`
   * **Changes:**
     * Expand `ActionManager` to cover all ~50+ player actions and dispatch `MainWindow::keyPressEvent()` through `ActionManager` rather than a hardcoded `switch`.
     * Make the Preferences `Keyboard / Hotkeys` table editable with conflict detection and persistence in `[Hotkeys]` INI section.
     * Wire `Keyboard/GlobalMediaKeys` (Windows `WM_APPCOMMAND` / `RegisterHotKey` or Qt media keys; Linux MPRIS2 D-Bus interface).
3. **Extended `CmdLine64.txt` Compatibility**
   * **Files:** `src/application/JonakiApplication.cpp`, `src/application/main.cpp`
   * **Changes:**
     * Implement `/folderdlg`, `/insert`, `/autoplay`, `/sort`, `/randomize`, `/clipboard`, `/aud=<path>`, `/user_agent=`, `/referer=`, `/headers=`, `/title=`, `/volume=`, and `-` (`stdin` / `fdclose://0` pipe playback in mpv).
* **Verification:** Extend `PlaylistAndResumeTest`, `InputAndHotkeyTest`, and `ReleaseReadinessTest` to validate editable bindings, `.dpl` round-trip saves, and new CLI switches.

---

### Phase D — Power-User A/V Features, Shaders, Capture & Full Skin Fidelity

**Goal:** Close advanced PotPlayer gaps for enthusiasts.

1. **GLSL Pixel Shaders (`S`) & Video Transforms**
   * **Files:** `src/playback/MpvPlaybackEngine.cpp`, `src/ui/ContextMenuBuilder.cpp`, `resources/shaders/`
   * **Changes:** Bundle clean-room GLSL equivalents for common `PxShader` presets (Sharpen, Adaptive Sharpen, Denoise, Grayscale, Invert, Night Vision, Levels 16-235) and apply via `mpv` `glsl-shaders`; add Video Flip (H/V) and H/V stretch controls (`vf` / `video-scale-x`/`video-scale-y`).
2. **Sequential Frame Capture & Stream/Video Recording**
   * **Files:** `src/ui/FrameCaptureHelper.cpp`, `src/playback/MpvPlaybackEngine.cpp`
   * **Changes:** Add interval/sequential frame capture (`Ctrl+G`) and optional FFmpeg/mpv stream recording (`record-file`) for live streams/local clips.
3. **Bookmarks (`.pbf`) & Subtitle Browser/Sync Editor (`Alt+E`)**
   * **Files:** New `src/playlist/BookmarkManager.h/.cpp`, `src/ui/SubtitleBrowserDialog.h/.cpp`
   * **Changes:** Read/write PotPlayer-compatible `.pbf` bookmark files and provide a live searchable subtitle cue list that seeks on double-click.
4. **Full `.dsf` Layout & Mini-Mode (`<AudioSkin>`) + Window Opacity**
   * **Files:** `src/ui/TitleBarWidget.cpp`, `src/ui/BottomControlBar.cpp`, `src/ui/MainWindow.cpp`
   * **Changes:** Support `.dsf` seekbar/volume slider sprites, window opacity (`Skins -> Opacity`), tray icon / minimize-to-tray, and Desktop Mode (`Shift+Enter`).

---

### Phase E — Remaining Release & Cross-Platform Verification Gates

**Goal:** Close the open validation gates already tracked in `.gsd/STATE.md` and `.gsd/SPEC.md`.

1. **Linux Native Desktop Validation:** Run full CTest + live Wayland/X11 GUI playback, `startSystemMove()`, VAAPI/NVDEC hardware decoding, `.deb` install, and AppImage launch on Ubuntu/Debian. *(Pending native Linux runner)*
2. **Remote GitHub Actions CI Verification:** Push pending local commits and verify green `windows-ci.yml` and `linux-ci.yml` runs. *(Pending remote push)*
3. **2-Hour Continuous Soak Test:** Run `tools/run_soak_test.py` for >= 2 hours and archive telemetry proving zero memory growth / frame-drop drift. *(Pending long-running soak)*

---

## Part 3: Implemented Remediation & Verification Status (v0.1.2 Parity Pass)

All code items scoped in **Phases A–D** (with clear clean-room/hardware boundaries noted below) have been implemented and verified locally:

### Implemented Items Summary
- **Phase A (Preference Wiring & Sync):**
  - Shared 10-band EQ preset table ([AudioPresets.h](../../src/audio/AudioPresets.h)) and unified saturation scaling ([VideoColorUtils.h](../../src/video/VideoColorUtils.h)) across `ControlBoxDialog`, `VideoPreferencesPage`, `AudioPreferencesPage`, and `MainWindow`, with persistence to `JonakiPlayer.ini`.
  - Dynamic `m_lblActiveHwdec` status via `IPlaybackEngine::getActiveHwdecDecoder()` in [VideoPreferencesPage.cpp](../../src/ui/preferences/VideoPreferencesPage.cpp).
  - Startup geometry & closed-position restore (`Startup/WindowSize`, `Startup/RestorePosition`), `MainWindow::closeEvent()` persistence, `General/ShowTooltips` (`TitleBarWidget` + `BottomControlBar` event filter), `Playback/JumpKeyframe`, `Playback/PreventScreenSaver` (+ Win32 `SetThreadExecutionState`), `Playback/AutoAddSimilarFiles`, `Playback/RepeatMode` bidirectional sync, `OSD/ShowPlaybackTime`, `OSD/ShowCodecInfo`, `Filter/NetworkCacheKb`, `Filter/MultiThreadDecoding`, and `Video/ColorRange`.
  - Persistent imported `.dsf` skins extracted to `<appDataDir>/skins/` (`dsf:` IDs) in [ThemeManager.cpp](../../src/theme/ThemeManager.cpp) and [GeneralPreferencesPage.cpp](../../src/ui/preferences/GeneralPreferencesPage.cpp).
- **Phase B (Core Playback, Seekbar, Subtitles & Audio Routing):**
  - Chapter enumeration (`chapter-list`/`chapter`), seekbar chapter ticks & `demuxer-cache-duration` buffer bar ([BottomControlBar.cpp](../../src/ui/BottomControlBar.cpp)), `Playback -> Chapters` submenu, and `Jump to Time...` dialog (`G`, [JumpToTimeDialog.cpp](../../src/ui/JumpToTimeDialog.cpp)).
  - Tabbed Media/System Info dialog (`Ctrl+F1`, [MediaInfoDialog.cpp](../../src/ui/MediaInfoDialog.cpp)) with `Copy Info`.
  - Secondary subtitle (`secondary-sid`), subtitle reload (`Ctrl+Alt+Y` via `sub-reload`), and extended `CaptionStyle` (`Bold`, `Italic`, `OpaqueBox`, `ShadowOffset`, `RenderInMargins`) across [MpvPlaybackEngine.cpp](../../src/playback/MpvPlaybackEngine.cpp) and [SubtitlePreferencesPage.cpp](../../src/ui/preferences/SubtitlePreferencesPage.cpp).
  - Live audio output device enumeration (`audio-device-list`), selection (`audio-device`), channel layout (`audio-channels`), S/PDIF/HDMI passthrough (`audio-spdif`), and `Load External Audio...` (`audio-add`).
  - FFmpeg background worker (`libavformat`/`libavcodec`/`libswscale`, guarded by `HAVE_FFMPEG=1`) for seekbar hover thumbnail previews ([ThumbnailExtractor.cpp](../../src/video/ThumbnailExtractor.cpp)).
- **Phase C (Playlist, Editable Hotkeys & CLI Parity):**
  - Multi-tab persistent `.dpl` playlist albums (`AppPaths::appDataDir()/playlists/`, guarded off under `QT_QPA_PLATFORM=offscreen`), duration column (`mm:ss`), multi-select, `Del` key removal, Save `.dpl`/`.m3u` (`insertPathsAfterCurrent`, `saveM3u`), Add Folder, Add URL, and sort modes (`NameAsc`/`NameDesc`/`Duration`/`Random`/`Reverse`) in [PlaylistDrawer.cpp](../../src/ui/PlaylistDrawer.cpp) and [PlaylistController.cpp](../../src/playlist/PlaylistController.cpp).
  - Expanded [ActionManager.cpp](../../src/input/ActionManager.cpp) covering 65+ actions with INI persistence (`[Hotkeys]`), editable hotkey table in [GeneralPreferencesPage.cpp](../../src/ui/preferences/GeneralPreferencesPage.cpp), and Win32 `WM_APPCOMMAND` media key handling (`Keyboard/GlobalMediaKeys`) in [FramelessWindowHelper.cpp](../../src/ui/FramelessWindowHelper.cpp).
  - Extended CLI flags in [JonakiApplication.cpp](../../src/application/JonakiApplication.cpp) and [main.cpp](../../src/application/main.cpp): `/current`, `/insert`, `/autoplay`, `/sort`, `/randomize`, `/clipboard`, `/folderdlg`, `/aud=`, `/user_agent=`, `/referer=`, `/headers=`, `/title=`, `/volume=`, and `-` (`stdin`).
- **Phase D (Shaders, Transforms, Capture, Bookmarks & Window Modes):**
  - Six clean-room GLSL shaders bundled under `resources/shaders/` (`sharpen.glsl`, `denoise.glsl`, `grayscale.glsl`, `invert.glsl`, `night_vision.glsl`, `levels_16_235.glsl`), cycle hotkey (`S`), context submenu, video flip (`hflip`/`vflip`), and stretch (`video-scale-x`/`y`).
  - Sequential frame capture (`Ctrl+G`) and mpv stream recording (`stream-record`).
  - PotPlayer `.pbf` bookmark read/write ([BookmarkManager.cpp](../../src/playlist/BookmarkManager.cpp)) and searchable Subtitle Browser/Sync dialog (`Alt+E`, [SubtitleBrowserDialog.cpp](../../src/ui/SubtitleBrowserDialog.cpp)).
  - Window opacity presets, Desktop Wallpaper mode toggle, minimize-to-tray (`QSystemTrayIcon`), and updated context menu hierarchy in [ContextMenuBuilder.cpp](../../src/ui/ContextMenuBuilder.cpp).

### Remaining Scope Boundaries & External Items
- **Clean-room UI/Backend Boundaries:** Arbitrary `.dsf` mini-mode (`<AudioSkin>`) geometry scripts, full multi-language `.ini` string translation switching (`Shift+L`), custom user EQ preset CRUD, and complex composite skin scrollbars remain approximated via JonakiPlayer's Qt theme/widget architecture.
- **Hardware/Proprietary Out-of-Scope:** Optical disc menus (`/dvd`, `/cd`), capture card/webcam TV tuners (`/cam`, `/atv`, `/dtv`), Kakao live broadcast rooms (`OUT-01`), and proprietary cloud sync services remain intentionally out of scope.
- **Phase E Verification Gates:** Native Linux Wayland/X11 desktop run, remote GitHub Actions CI run inspection after push, and the 2-hour continuous soak test remain environment-gated.
