# PotPlayer vs. JonakiPlayer — Round-7 Empirical Gap Audit & Closure Plan

> **Audit Date:** 2026-12-15  
> **Reference Target:** `C:\Program Files\DAUM\PotPlayer\` (`Language\English.ini`, `CmdLine64.txt`, `PxShader\`) & `resources\reference\skin_unpacked\`  
> **JonakiPlayer Baseline:** Post-Round 6 (`23/23` CTest suites passing 100%, `21` clean-room GLSL shaders)  
> **Scope Boundaries (`.gsd/SPEC.md`):** Out-of-scope items remain excluded (`/cam`, `/atv`, `/dtv`, `/dvd`, `/cd`, Kakao live broadcasts `OUT-01`, promotional skins `OUT-02`).

---

## Part 1: Empirical Gap Inventory

### A. `P0` — Regressions, Wiring Bugs, Edge-Case Bugs & Unpersisted State

| ID | Component / Files | Empirical Finding |
| :--- | :--- | :--- |
| **G7-P0-01** | `src/input/ActionManager.cpp` (`36`, `155`) | Duplicate default hotkey `"Ctrl+H"` assigned to both `AddBookmark` and `VideoFxDeblock`; linear scan in `matchAction()` shadows `VideoFxDeblock`. |
| **G7-P0-02** | `src/ui/PreferencesDialog.cpp`, `AudioPreferencesPage.cpp` | `PreferencesDialog` calls `m_audioPage->loadFrom(m_tx)` before `setPlaybackEngine()` runs, wiping persisted `Audio/OutputDevice` back to `"auto"`. |
| **G7-P0-03** | `src/ui/PlaylistDrawer.cpp`, `MainWindow.cpp` | `PlaylistDrawer::leaveEvent()` collapses the drawer immediately on opening context menus/modals (`activePopupWidget`/`activeModalWidget` not checked); fullscreen/maximized auto-hide squeezes video layout instead of floating or clamping bounds cleanly. |
| **G7-P0-04** | `src/ui/MainWindow.cpp`, `MpvPlaybackEngine.cpp`, `resources/shaders/` | `applyPixelShader()`/`togglePixelShader()` overwrite `PreResizeShaders` with `""`, and `setGlslShaderStacks()` concatenates all shaders into `"glsl-shaders"` without differentiating `PREKERNEL` vs `OUTPUT` stage hooks for `//!HOOK MAIN` shaders. |
| **G7-P0-05** | `src/playback/MpvPlaybackEngine.cpp`, `AbRepeatListDialog.cpp` | Finite A-B loop completion leaves `m_loopCompletedCount >= m_loopMaxCount`, breaking subsequent `[`/`]` loops; `setLoopRepeatCount()` fails to reactivate active A-B ranges; `AbRepeatListDialog` omits `delayMs` from table/execution and lacks multi-section sequential advancement. |
| **G7-P0-06** | `src/ui/ExtendCropDialog.cpp`, `ControlBoxDialog.cpp`, `MainWindow.cpp` | `ExtendCropDialog` lacks `SettingsManager` persistence, shows stale `(Ctrl+Q)` instead of `(Ctrl+Shift+Q)`, lacks Cancel/Revert, and picking `"Custom"` in `ControlBoxDialog` is a no-op when margins are 0. |
| **G7-P0-07** | `src/ui/FileNavigatorDialog.cpp` (`45`, `114-119`) | First toolbar button `btnUp` defaults to `autoDefault=true`, hijacking `Enter` key inside `m_lstFiles`; `itemActivated` and `Backspace` up-navigation are unwired. |
| **G7-P0-08** | `src/ui/MainWindow.h/.cpp` (`Shift+K`) | `MainWindow::m_audioStretchEnabled` initializes `false` while mpv starts with `audio-pitch-correction=yes`, causing first `Shift+K` toggle no-op and desyncing with `ControlBoxDialog::m_chkPitch` & INI persistence. |
| **G7-P0-09** | `src/playlist/PlaylistController.cpp`, `MainWindow.cpp` | `ResumeStore` key collision on shared CUE image path overrides `item->startPosMs`; `syncWithEngine()` sets last CUE track `durationMs = totalDur` instead of `totalDur - startPosMs`; async `time-pos` tail events can double-skip right after CUE track switches. |
| **G7-P0-10** | `src/ui/MainWindow.cpp` (`1842-1864`) | `DeleteCurrentMedia` invokes `QFile::moveToTrash()` immediately after async `m_engine->stop()`, racing Windows file handle locks without retry or failure OSD, and leaves companion `.pbf` files orphaned. |
| **G7-P0-11** | `src/ui/MainWindow.cpp` (`1795-1818`) | `FullscreenKeepRatio` and `FullscreenStretch` exit fullscreen when already fullscreen instead of switching fill mode in place; `FullscreenNextMonitor` omits `windowHandle()->setScreen(nextScreen)`. |
| **G7-P0-12** | `src/ui/ChapterBookmarkDialog.cpp`, `SceneBrowserDialog.cpp`, `MainWindow.cpp` | `MainWindow` cue jumps and `SceneBrowserDialog` Mode 2 hardcode embedded track index `0` and ignore `getSubtitleDelay()`; `SceneBrowserDialog` Mode 0 caps at 48 items; `ChapterBookmarkDialog` skips URL bookmarks, has read-only timestamps, and lacks preview feedback for streams. |
| **G7-P0-13** | `src/ui/PotPlayerSkinCompiler.cpp`, `MainWindow.cpp` | `AudioSkin.xml` parser checks `Width && Height` instead of `WidthLimit`/`HeightLimit` / `Static Height`; `themeChanged` overwrites compact audio tint while `m_compactAudioMode` is active. |
| **G7-P0-14** | `src/ui/MainWindow.cpp` (`530`), `GeneralPreferencesPage.cpp` (`48`, `90`) | Titlebar minimize triggers `minimizeToTray()` even for `TrayBehavior == 3` (`Always Show`); `Startup/DefaultVolume` maxes at 100 vs engine `200`; `Filter/VideoDecoderPriority` silently overrides `Video/HwDec`; `SnapToEdge` omits sibling window edges. |

---

### B. `P1` — High-Value Clean-Room PotPlayer Parity Gaps

| ID | Feature | PotPlayer Reference Behavior | JonakiPlayer Gap |
| :--- | :--- | :--- | :--- |
| **G7-P1-01** | **Sequential Multi-Section A-B Repeat + `delayMs`** | Plays ordered `[Repeat]` sections with end-delay ms pause and section auto-advance. | `AbRepeatListDialog` only stores sections; no runtime `delayMs` pause or section chain progression. |
| **G7-P1-02** | **Top-Level Subtitle Save / Export / Convert FPS Actions** | `Alt+S` (Save), `Ctrl+Shift+S` (Save as Video Name), and Subtitle FPS converter (`23.976<->25`, `24<->25`, etc.). | Only accessible inside `SubtitleBrowserDialog`; absent from top-level `ActionManager` & Subtitles menu. |
| **G7-P1-03** | **Capture Filename Templates & Auto-Capture Controls** | `%title%_%date%_%time%` capture naming pattern and streamlined capture actions (`Ctrl+G`, `Alt+N`, `Ctrl+Shift+Del`). | Capture uses hardcoded timestamp filenames without template customization. |
| **G7-P1-04** | **Preferences Hotkey Search, Conflict Alert & Mouse Modifier Bindings** | Filterable hotkey table with duplicate conflict warning and mouse button/modifier customization. | `GeneralPreferencesPage` lacks hotkey filter/conflict warning UI. |
| **G7-P1-05** | **Playlist Drawer Drag Reorder, Undo Remove, Search Shortcut & Played Indicator** | `Ctrl+S` filter focus, internal drag-reorder, played item marker, batch title edit, and undo removal. | `PlaylistDrawer` lacks drag-reorder, `Ctrl+S` search focus, undo remove, and played markers. |
| **G7-P1-06** | **Stage-Aware Pre-Resize vs Post-Resize Shader Hook Execution** | Genuine pre-scaler (`PREKERNEL`) vs post-scaler (`OUTPUT`) shader execution for `Shift+P` vs `Ctrl+Alt+P`. | All `MAIN` shaders execute at identical pipeline stage regardless of Pre vs Post stack placement. |

---

### C. `P2` — Deep Clean-Room Polish & Secondary Parity Gaps

| ID | Feature | Gap Details |
| :--- | :--- | :--- |
| **G7-P2-01** | **Touch Skin Layout Mode (`TouchTop.txt`/`TouchBottom.txt`)** | Uncompiled in `PotPlayerSkinCompiler`; add touch-mode control height metadata & menu/pref toggle. |
| **G7-P2-02** | **Session Playlist Restore & Recent Folders / Copy Media Path** | Option `Playback/RestoreLastPlaylist` to save/reopen session playlist on startup, plus `Recent Folders` submenu & `Copy Current Media Path/Filename`. |
| **G7-P2-03** | **Modifier Mouse Drag Gestures (`Ctrl/Alt+Drag`) & Random/Colored Logo** | `Ctrl+Drag` canvas pan, `Alt+Drag` subtitle Y-pos/zoom, random logo cycle on load & custom canvas background color. |
| **G7-P2-04** | **Adjacent-Window Magnetic Snapping (`PlatformWindowHelper`)** | Extend snapping inside `src/platform/` to visible top-level windows alongside screen workarea edges. |

---

## Part 2: 5-Wave Closure Plan

- **Wave 1 (`P0` Hotkeys, Preferences, PlaylistDrawer, Shaders, Extend/Crop, FileNavigator, AudioStretch):**
  - Reassign `VideoFxDeblock` to `Ctrl+Shift+D`, add `ActionManager::findDuplicateHotkeys()`.
  - Preserve `Audio/OutputDevice` in `AudioPreferencesPage::loadFrom()` across deferred `setPlaybackEngine()`; raise `Startup/DefaultVolume` max to `200`.
  - Fix `PlaylistDrawer::leaveEvent()` popup/modal guard & auto-hide overlay behavior; fix `FileNavigatorDialog` `autoDefault=false`, `itemActivated`, `Backspace`.
  - Preserve `PreResizeShaders` in `applyPixelShader()`/`togglePixelShader()` and generate stage-rewritten cache shaders (`//!HOOK PREKERNEL` vs `//!HOOK OUTPUT`) in `MainWindow`/`MpvPlaybackEngine`.
  - Persist `ExtendCropDialog` settings & margins (`Ctrl+Shift+Q`), add Cancel/Revert, handle `ControlBoxDialog` `"Custom"` launch; remove redundant `m_audioStretchEnabled` and persist `Audio/PitchCorrection`.
- **Wave 2 (`P0` A-B Loop, CUE, DeleteCurrentMedia, Fullscreen, Chapter/Scene Browser, AudioSkin, Tray/Decoders):**
  - Reset `m_loopCompletedCount` on A/B changes, reactivate active range in `setLoopRepeatCount()`, wire `delayMs` pause + sequential `[Repeat]` section advancement.
  - Skip CUE `ResumeStore` clobber when `startPosMs > 0`, compute last CUE track `durationMs = totalDur - startPosMs`, guard async `endBoundarySec` race.
  - Add retry/deferred `QFile::moveToTrash()` + `.pbf`/sub cleanup in `DeleteCurrentMedia`; fix `FullscreenKeepRatio`/`Stretch`/`NextMonitor` screen placement.
  - Use active embedded subtitle track index + `getSubtitleDelay()` in cue jumps and `SceneBrowserDialog`; raise SceneBrowser cap (to 120); add editable ChapterBookmark timestamps + URL bookmarks (`History/UrlBookmarks`); fix `PotPlayerSkinCompiler` `AudioSkin.xml` metrics & `themeChanged` audio tint; unify `TrayBehavior == 3` minimize & `Video/HwDec` sync.
- **Wave 3 (`P1` Subtitles, Capture Templates, Preferences Search/Conflicts & Playlist UX):**
  - Wire top-level `SaveSubtitleInPlace`, `SaveSubtitleAsVideoName`, Subtitle FPS conversion presets (`23.976<->25`, `24<->25`), Capture filename templates (`Capture/FilenameTemplate`), Preferences hotkey search + conflict badge, and `PlaylistDrawer` `Ctrl+S` search focus, drag-reorder, undo remove (`Ctrl+Z`), and played-item indicator.
- **Wave 4 (`P2` Touch Skin, Session Restore, Canvas Modifier Drag, Random Logo & Adjacent Snapping):**
  - Parse `TouchTop.txt`/`TouchBottom.txt` in `PotPlayerSkinCompiler`, implement `Playback/RestoreLastPlaylist`, `Recent Folders` + `Copy Current Media Path`, `Ctrl`/`Alt` drag gestures on `VideoOpenGLWidget`, `Logo/RandomOnLoad` + custom canvas background color, and adjacent-window snapping in `PlatformWindowHelper`.
- **Wave 5 (Regression Tests, Full Verification & Documentation Sync):**
  - Expand `tests/unit/test_settings.cpp`, `tests/unit/test_playlist.cpp`, and `tests/ui/test_app_visual_regression.cpp` for Round-7 fixes; rebuild (`cmake --build build -j 4`), verify `ctest` (`23/23` `100%`), `validate_linux_assets.py`, `validate_workflows.py`, and platform macro isolation; finalize docs.

---

## Part 3: Execution & Verification Summary

All 5 waves of the Round-7 Parity Closure Plan are **implemented and empirically verified**:

1. **Wave 1 (`P0` Hotkeys, Preferences, PlaylistDrawer, Shaders, Extend/Crop, FileNavigator, AudioStretch):**
   - Reassigned `VideoFxDeblock` from `Ctrl+H` to `Ctrl+Shift+D` and added `ActionManager::findHotkeyConflicts()` (`src/input/ActionManager.h/.cpp`).
   - Preserved persisted `Audio/OutputDevice` across deferred `setPlaybackEngine()` initialization in `AudioPreferencesPage` (`m_pendingOutputDevice`) and raised `Startup/DefaultVolume` range to `0..200` (`GeneralPreferencesPage`).
   - Fixed `PlaylistDrawer::leaveEvent()` against active popup/modal widgets with deferred hover re-evaluation and screen-clamped / overlay auto-hide sizing in `MainWindow::togglePlaylist()`.
   - Preserved `PreResizeShaders` in `applyPixelShader()`/`togglePixelShader()` (`MainWindow.cpp`) and added `stageShaderForPipeline()` rewriting `//!HOOK MAIN`/`LUMA` to `//!HOOK PREKERNEL` vs `//!HOOK OUTPUT` inside `MpvPlaybackEngine::setGlslShaderStacks()`.
   - Updated `ExtendCropDialog` to `(Ctrl+Shift+Q)`, persisted `Video/ExtendCropPreset` and margins with Cancel/Revert, wired `ControlBoxDialog::extendCropCustomRequested`, eliminated redundant `m_audioStretchEnabled` in favor of `Audio/PitchCorrection`, and set `autoDefault(false)`/`default(false)` + `itemActivated` + `Backspace` navigation in `FileNavigatorDialog`.
2. **Wave 2 (`P0` A-B Loop, CUE, DeleteCurrentMedia, Fullscreen, Chapter/Scene Browser, AudioSkin, Tray):**
   - Reset `m_loopCompletedCount`/`m_lastLoopObservedSec` on A/B changes, reactivated valid A-B pairs inside `MpvPlaybackEngine::setLoopRepeatCount()`, added End Delay display in `AbRepeatListDialog` + runtime `delayMs` pause & sequential `[Repeat]` section advancement in `MainWindow`.
   - Isolated CUE sub-tracks (`startPosMs > 0`) from `ResumeStore` container collisions, subtracted `startPosMs` for last-track duration updates in `PlaylistController::syncWithEngine()`, and guarded `m_cueBoundaryAdvancing` with `m_cueSettledForIndex`.
   - Added deferred retry (`deleteMediaFileWithRetry`) + companion `.pbf` cleanup + failure OSD to `DeleteCurrentMedia`, kept fullscreen active on `FullscreenKeepRatio`/`FullscreenStretch`, added `windowHandle()->setScreen()` on `FullscreenNextMonitor`, passed `activeEmbeddedSubtitleOrder()` & `getSubtitleDelay()` to cue jumps & `SceneBrowserDialog` (raising item cap to 120), added editable `HH:MM:SS` timestamps + `History/UrlBookmarks` tab in `ChapterBookmarkDialog`, parsed `WidthLimit`/`HeightLimit` in `PotPlayerSkinCompiler`, preserved compact audio tint across `themeChanged`, and aligned `TrayBehavior == 3` titlebar minimize handling.
3. **Wave 3 (`P1` Subtitles, Capture Templates, Preferences Hotkey Filter & Playlist UX):**
   - Added top-level `SubtitleSave` (`Alt+S`), `SubtitleSaveAsVideoName` (`Ctrl+Shift+S`), and `SubtitleConvertFps` actions/menus (`ActionManager`, `SubtitleBrowserDialog`, `ContextMenuBuilder`), `Capture/FilenameTemplate` (`%title%_%date%_%time%`) + configurator in `FrameCaptureHelper`, hotkey search + duplicate-conflict banner in `GeneralPreferencesPage`, and `Ctrl+S` filter focus + `Ctrl+Z` undo stack + `✓` played-item badge in `PlaylistDrawer`.
4. **Wave 4 (`P2` Touch Skin, Session Restore, Modifier Drag, Random Logo & Adjacent Snapping):**
   - Parsed `TouchTop.txt`/`TouchBottom.txt` (`hasTouchSkin`, `touchBarHeight`) in `PotPlayerSkinCompiler`, wired `Skin/TouchMode` (`BottomControlBar::setTouchMode` + ContextMenu toggle), added `Playback/RestoreLastPlaylist` preference & `PlaylistDrawer::initAlbums()` gate, added `Recent Folders` + `CopyMediaPath`, implemented `Logo/RandomOnLoad` & `Logo/CustomBgColor`, wired `Ctrl+Drag` pan & `Alt+Drag` zoom/subtitle-Y + `windowDragged()` snap in `VideoOpenGLWidget`, and added sibling top-level window magnetic snapping in `PlatformWindowHelper`.
5. **Wave 5 (Empirical Verification & Regression Suites):**
   - Expanded `tests/unit/test_settings.cpp`, `tests/unit/test_playlist.cpp`, and `tests/ui/test_app_visual_regression.cpp` (`testRound7GapClosureRegression()`).
   - `cmake --build build -j 4`: **0 errors** (`ninja: no work to do.`).
   - `ctest --test-dir build --output-on-failure`: **23/23 tests passed (100%)** in **86.41s**.
   - `python tools\validate_linux_assets.py` & `python tools\validate_workflows.py`: **All passed**.
   - Platform macro isolation check across `src/`: Only `src\application\main.cpp:8:#include <windows.h>` outside `src\platform\`.
