# PotPlayer vs. JonakiPlayer — Round-5 Empirical Gap Audit & Closure Plan

> **Date:** 2026-12-14  
> **Baseline:** v0.1.3 (Post-Round-4 Waves 1–5)  
> **Methodology:** Deep empirical source audit of `src/`, `resources/`, `tests/`, and PotPlayer reference (`C:\Program Files\DAUM\PotPlayer\Language\English.ini`, `Menus\SimpleMenu.xml`, `CmdLine64.txt`, `PxShader\`, `UrlList\`).

---

## Part 1: Empirical Round-5 Gap Inventory

### 1.1 Critical Bugs, Broken Wiring & Dead Code (`P0`)
1. **Audio-only recording (`Shift+G`) leaves `vid="no"` stuck on `m_mpv` (`MpvPlaybackEngine.cpp`, `ContextMenuBuilder.cpp`):**
   - `startAudioRecording()` sets `vid="no"` and `m_audioOnlyRecording = true`, but `MPV_EVENT_END_FILE`, `loadMedia()`, and `stop()` never restore `vid="auto"` or reset `m_audioOnlyRecording`. Also `ContextMenuBuilder` checks `isRecording()` for both video and audio recording menu actions.
2. **`MainWindow::closeEvent()` skips saving settings when maximized, fullscreen, or Compact Audio Mode (`MainWindow.cpp`):**
   - `sm.saveToFile(...)` is inside `if (!isMaximized() && !isFullScreen() && !m_compactAudioMode)`, discarding runtime changes on exit in those window states; `Playback/FinishAction` also lacks INI persistence.
3. **`ControlBoxDialog` (`F7`) `Extend / Crop` & `3D Mode` combo boxes use mismatched strings (`ControlBoxDialog.cpp`, `MpvPlaybackEngine.cpp`):**
   - `"16:9 Extend"`, `"Side-by-Side"`, `"Top-Bottom"`, and `"Anaglyph Red-Cyan"` do not match `applyVideoFilters()` keys (`"4:3 Crop"`, `"16:9 Crop"`, `"2.35:1 Cinema Crop"`, `"16:9 Expand"`, `"4:3 Expand"`, `"SBS -> 2D Left"`, `"TAB -> 2D Top"`, `"SBS -> Anaglyph"`, `"TAB -> Anaglyph"`).
4. **`ControlBoxDialog` & hotkey state desync (`ControlBoxDialog.cpp`, `MainWindow.cpp`, `ContextMenuBuilder.cpp`):**
   - `ControlBoxDialog` `"Load Subtitle..."` calls `m_engine->loadExternalSubtitle()` directly without syncing `MainWindow::m_lastExternalSubPath`, and style/transform/3D/crop hotkeys & menu actions omit `syncControlBox()`.
5. **`General/TrayBehavior` ignored on native/taskbar minimize (`MainWindow.cpp`):**
   - Only `TitleBarWidget::minimizeClicked` routes to `minimizeToTray()`; `changeEvent(QEvent::WindowStateChange)` ignores `isMinimized()` tray routing.
6. **`Logo/ShowOnLoad` preference is dead code (`MainWindow.cpp`):**
   - `IdleLogoOverlay::setLoading(false)` is called on playback state changes, but `setLoading(true)` is never triggered when loading media.
7. **Sticky HTTP headers leak across streams (`MpvPlaybackEngine.cpp`):**
   - `setHttpOptions()` only writes `user-agent`, `referrer`, and `http-header-fields` when non-empty and never resets them cleanly between `loadMedia()` calls.
8. **`MainWindow::keyPressEvent()` swallows `Qt::Key_Escape` before `ActionManager` (`MainWindow.cpp`):**
   - Early `return` on `Key_Escape` when `!isFullScreen()` blocks custom bindings assigned to `Esc`.
9. **Settings defaults, precedence, Shuffle self-repeat & Open Playlist filter (`SettingsManager.cpp`, `MainWindow.cpp`, `PlaylistController.cpp`, `PlaylistDrawer.cpp`):**
   - `SettingsManager::resetToDefaults()` omits several persisted `Subtitles/*` defaults (`FontColor`, `BorderSize`, `Bold`, `Italic`, `OpaqueBox`, `ShadowOffset`, `RenderInMargins`, `VerticalMargin`) and `Playback/FinishAction`; Shuffle `playNext()` can pick `m_currentIndex` immediately when `total > 1`; `PlaylistDrawer` `"Open Playlist..."` omits `.pls`, `.asx`, `.wpl`, `.cue`, `.xspf`.

### 1.2 Major Feature Parity Gaps (`P1`)
10. **Audio Effects, PreAmp & Channel Cycle Hotkeys:** Missing `ActionManager` bindings & hotkeys for `Crystal`, `Denoise`, `Echo`, `VoiceRemoval`, `VoiceEmphasis`, `SwapStereo`, `PreAmp +/-`, and channel-mode cycle (`Alt+Shift+C`).
11. **Deinterlacer Method (`Bob`, `Yadif`, `Bwdif`), Colorspace (`BT.601/709/2020`), Resizer Quality (`Lanczos`/`Spline36`/`EWA Lanczos`) & Real-Time Video Effects (`Soften`, `Sharpen`, `Deblock`, `Denoise3D`, `AutoLevels`):** Missing engine properties/filters, `VideoPreferencesPage` selectors, `ContextMenuBuilder` Video Effects submenu, and `Ctrl+B/R/H/N/L` hotkeys.
12. **Additional Clean-Room Shaders & Extend/Crop Presets:** PotPlayer ships 34 `PxShader` effects; expand `resources/shaders/` (`adaptive_sharpen.glsl`, `procamp_levels.glsl`, `spotlight.glsl`, `soften.glsl`, `contour.glsl`) and add `16:10 Extend` / `1.85:1 Crop` presets.
13. **`SubtitleBrowserDialog` Embedded Track Switcher & Subtitle Extensions (`.lrc`, `.rt`):** `parseEmbeddedSubtitles(..., 0)` hardcodes stream 0; add an embedded track selector dropdown and register `.lrc`/`.rt` extensions in `SubtitleManager`.
14. **Subtitle Navigation (`Home`/`End`/`Ctrl+Home`), Horizontal Position (`Alt+Left/Right`) & Secondary Subtitle Position:** Allow stepping across cues cleanly during playback and adjusting secondary subtitle vertical position (`secondary-sub-pos`).
15. **Chapter Hotkeys (`PgUp`/`PgDown`), Halfway/Pre-End Jumps (`Ctrl+Backspace`/`Shift+Backspace`) & Speed Presets (`0.5x..2.0x` + configurable step).**
16. **`.cue` CUE-Sheet & `.xspf` Playlist Support + Playlist Drawer Depth:** Add `.cue` & `.xspf` parsing, recursive vs non-recursive folder open setting (`Playback/RecursiveFolderAdd`), `Sort by Path`, `Remove Unselected`, and Drawer Auto-Hide toggle.
17. **`Open -> Recent Files` Menu & Persistent Favorites (`Alt+Insert`/`Ctrl+Insert`):** Expose recent file history in `ContextMenuBuilder` with clear action, plus a persistent Favorites menu.
18. **Boss Key Action (Pause+Mute+Hide/Restore), Dynamic Tray Tooltip & Full Tray Controls, and CLI `/cap` + `"url\title"`:** Upgrade Boss Key and System Tray into complete PotPlayer equivalents and align `JonakiApplication` CLI parsing.

### 1.3 UX & Polish Gaps (`P2`)
19. **Seekbar Chapter Title in Hover Tooltip (`BottomControlBar`)** when hovering near a chapter marker.
20. **Subtitle Custom Font Color Picker (`SubtitlePreferencesPage`) & Custom Image Logo Option (`GeneralPreferencesPage` + `IdleLogoOverlay`).**

---

## Part 2: 5-Wave Closure Plan

1. **Wave 1 — `P0` Stability, Lifecycle & Wiring Fixes:**
   - Fix `vid="auto"` & `isAudioOnlyRecording()`, unconditional `closeEvent()` INI save + `Playback/FinishAction`, `ControlBoxDialog` Extend/Crop & 3D strings + subtitle/hotkey sync, taskbar minimize tray routing, `Logo/ShowOnLoad` loading hook, HTTP header reset between streams, `Key_Escape` pass-through, `SettingsManager` defaults, Shuffle exclusion, and `PlaylistDrawer` playlist filter.
2. **Wave 2 — Audio & Video Pipeline Parity:**
   - Audio Effects/PreAmp/Channel hotkeys; Deinterlacer algorithms, Colorspace, Scaler quality, real-time FFmpeg Video Effects + `Ctrl+B/R/H/N/L` hotkeys; 5 new clean-room GLSL shaders (`17` total) + `16:10`/`1.85:1` Crop/Extend.
3. **Wave 3 — Subtitle & Navigation Parity:**
   - Embedded subtitle track switcher in `SubtitleBrowserDialog` + `.lrc`/`.rt`; cue jump hotkeys (`Home`/`End`/`Ctrl+Home`), `Alt+Left/Right` sub H-offset, `secondary-sub-pos`; `PgUp`/`PgDown` chapters, `Ctrl+Backspace`/`Shift+Backspace` jumps, Speed presets + step config.
4. **Wave 4 — `.cue`/`.xspf`, Recent Files, Favorites, Boss Key, Tray & CLI:**
   - `.cue` & `.xspf` readers + `RecursiveFolderAdd` + Drawer `Sort by Path` / `Remove Unselected` / Auto-Hide; `Open -> Recent Files` + `Favorites`; `PlayerAction::BossKey`; dynamic Tray tooltip & playback menu; `/cap` + `"url\title"`.
5. **Wave 5 — UX Polish, Regression Tests & Full Verification:**
   - Seekbar chapter-title hover tooltip, custom subtitle color picker, custom idle logo image option; expand tests, rebuild cleanly (`cmake --build build -j 4`), verify `ctest --test-dir build --output-on-failure` (`100%`), run static validators & platform isolation check, and document results.

---

## Scope Boundaries (Unchanged)
- Hardware tuners (`/cam`, `/atv`, `/dtv`), optical disc drives (`/dvd`, `/cd`), Kakao live broadcasts (`OUT-01`), and adware (`OUT-02`) remain out of scope per `.gsd/SPEC.md`.
- Native Linux Wayland/X11 desktop run, remote GitHub Actions CI run inspection, and 2-hour soak test remain external Phase E gates.

---

## Part 3: Execution & Verification Summary (Waves 1–5)

1. **Wave 1 — `P0` Stability, Lifecycle & Wiring Fixes:**
   - Added `IPlaybackEngine::isAudioOnlyRecording()` and restored `vid="auto"` + cleared `m_audioOnlyRecording` in `MpvPlaybackEngine` on `MPV_EVENT_END_FILE`, `loadMedia()`, and `stop()`; updated `ContextMenuBuilder` recording checkmarks so Video and Audio-Only recording toggles are mutually exclusive.
   - Moved `SettingsManager::saveToFile()` in `MainWindow::closeEvent()` outside the windowed-geometry guard and persisted `Playback/FinishAction`.
   - Aligned `ControlBoxDialog` Extend/Crop and 3D Mode combo-box options verbatim with `MpvPlaybackEngine::applyVideoFilters()`.
   - Added `ControlBoxDialog::subtitleLoadRequested` routed through `MainWindow::dispatchPlayerAction(PlayerAction::LoadSubtitle)` and added `syncControlBox()` calls on subtitle/transform/3D hotkeys and menu actions.
   - Wired `General/TrayBehavior` taskbar/native minimize inside `MainWindow::changeEvent()`, wired `IdleLogoOverlay::setLoading(true)` on `openMediaPath()` for `Logo/ShowOnLoad`, prevented `setHttpOptions()` sticky header leaks across subsequent streams with `m_httpOptionsArmed`, allowed `Qt::Key_Escape` pass-through to `ActionManager` when windowed, completed `SettingsManager::resetToDefaults()` `[Subtitles]` + `[Playback]` defaults, fixed `Filter/VideoDecoderPriority` precedence over `Video/HwDec`, prevented Shuffle immediate self-repeat when `total > 1`, and expanded `PlaylistDrawer` Open Playlist file filter.
2. **Wave 2 — Audio & Video Pipeline Parity:**
   - Added `ActionManager` hotkeys, `MainWindow` dispatch, and `ContextMenuBuilder` labels for all 6 `AudioEffects` (`Shift+C/D/R/V/A/T`), channel cycle (`Alt+Shift+C`), and `PreAmpUp`/`PreAmpDown` (`Shift+Up/Down`).
   - Added real-time FFmpeg `VideoEffects` (`Soften`, `Sharpen`, `Deblock`, `Denoise3D`, `AutoLevels`) with `Ctrl+B/R/H/N/L` hotkeys & menu toggles, `DeinterlaceMethod` (`Auto`, `Yadif`, `Bwdif`, `Bob 2x`), `OutputColorSpace` (`Auto`, `BT.709`, `BT.601`, `BT.2020`), `Video/Scaler` (`Bilinear`, `Bicubic`, `Spline36`, `Lanczos`, `EWA Lanczos`) in `VideoPreferencesPage` and `MpvPlaybackEngine`.
   - Added 5 clean-room GLSL shaders (`adaptive_sharpen.glsl`, `procamp_levels.glsl`, `spotlight.glsl`, `soften.glsl`, `contour.glsl`, bringing `resources/shaders/` to 17 `.glsl` shaders) plus `16:10 Expand` and `1.85:1 Crop` presets.
3. **Wave 3 — Subtitle & Navigation Parity:**
   - Added an embedded subtitle stream selector dropdown in `SubtitleBrowserDialog`, `.lrc` parser support, and `.lrc`/`.rt` registration in `SubtitleManager`.
   - Added cue navigation (`Home`/`End`/`Ctrl+Home`), horizontal subtitle alignment (`Alt+Left`/`Alt+Right` -> `sub-align-x`), `Subtitles/SecondaryPos` (`secondary-sub-pos`), `ChapterPrevious`/`ChapterNext` (`Ctrl+PgUp`/`Ctrl+PgDown`), `JumpMiddlePoint` (`Ctrl+Backspace`), `Jump30sBeforeEnd` (`Shift+Backspace`), speed preset submenu (`0.5x..2.0x`), and configurable `Playback/SpeedStep` in `PlaybackPreferencesPage`.
4. **Wave 4 — `.cue`/`.xspf`, Favorites, Boss Key, Tray & CLI:**
   - Added `.cue` CUE-sheet parsing (with `INDEX 01` `startPosMs` seek in `playIndex`) and `.xspf` parsing to `PlaylistController`, plus `Playback/RecursiveFolderAdd` toggle.
   - Added `PlaylistDrawer` `Remove Unselected` (`Ctrl+Del`) and `Sort by Full File Path`.
   - Added persistent `Favorites/Items` (`Album / Favorites` menu, `Alt+Ins`/`Ctrl+Ins`), `PlayerAction::BossKey` (pause + mute + hide + restore), dynamic tray tooltip + `Stop`/`Previous`/`Next`/`Mute` tray menu items, and CLI `/cap` + `"url\title"` separator in `JonakiApplication`.
5. **Wave 5 — UX Polish, Regression Tests & Verification:**
   - Added seekbar chapter-title hover tooltip (`BottomControlBar::setChapterEntries`), custom subtitle color picker (`SubtitlePreferencesPage`), and custom idle logo image picker (`GeneralPreferencesPage` + `IdleLogoOverlay::setCustomLogoPath`).
   - Added Round-5 assertions across `SettingsTest`, `PlaylistTest`, and `AppVisualRegressionTest`.
   - Clean build (`cmake --build build -j 4`): `124/124` incremental build steps exited `0`.
   - `ctest --test-dir build --output-on-failure`: **`23/23` passed (`100%` in `93.11 sec`)**.
   - Static checks: `validate_linux_assets.py` passed, `validate_workflows.py` passed, `17` `.glsl` shaders present, and platform macros remain isolated inside `src/platform/` and `src/application/main.cpp`.

### Deferred Items Beyond Round 5
- 360° VR projection panning, finite A-B loop count & `.pbf` `[Repeat]` multi-section manager, modal `H` Chapter/Bookmark editor, Scene Browser thumbnail grid (`Shift+Z`/`Alt+Z`), pre/post-resize shader ordering UI, and `AudioSkin.xml` compilation for Compact Audio Mode remain future optional parity candidates.
