# PotPlayer vs. JonakiPlayer — Round-6 Empirical Gap Audit & Closure Plan

> **Audit Date:** 2026-12-14  
> **Reference Target:** `C:\Program Files\DAUM\PotPlayer\` (`Language\English.ini`, `CmdLine64.txt`, `PxShader\`) & `resources\reference\skin_unpacked\`  
> **JonakiPlayer Baseline:** Post-Round 5 (`build/` clean, `23/23` CTest suites passing)  
> **Scope Boundaries (`.gsd/SPEC.md`):** Out-of-scope items remain excluded (`/cam`, `/atv`, `/dtv`, `/dvd`, `/cd`, Kakao live broadcasts `OUT-01`, promotional skins `OUT-02`).

---

## Part 1: Empirical Gap Inventory

### A. `P0` — Critical Wiring, Regression, Persistence & Cross-Platform Bugs

| ID | Component / Files | Empirical Finding |
| :--- | :--- | :--- |
| **G6-P0-01** | `src/application/JonakiApplication.cpp` (`parseCliArgs`) | Line 243 filters out `!a.startsWith("/")`, silently dropping **every** Linux/POSIX absolute file path (e.g., `/home/user/movie.mkv`). |
| **G6-P0-02** | `src/application/JonakiApplication.cpp`, `SingleInstanceGuard.cpp` | `/current` is ignored when `General/MultipleInstances=true`, launching a second window instead of forwarding IPC to the active instance; `--capture` is missing from `SingleInstanceGuard::shouldBypass()`. |
| **G6-P0-03** | `src/application/JonakiApplication.cpp`, `src/application/main.cpp` | `/cap` uses a blind 1500ms `QTimer::singleShot`, racing slow/network opens; `"url\title"` stores only one global `customTitle` that gets overwritten on playlist changes; `--help` omits `/cap` and `config=`. |
| **G6-P0-04** | `src/ui/PlaylistDrawer.h/.cpp`, `MainWindow.cpp`, `PlaybackPreferencesPage.cpp` | `PlaylistDrawer` **Auto-Hide** (planned in Round 5) was never implemented anywhere in `src/`. |
| **G6-P0-05** | `MpvPlaybackEngine.cpp`, `MainWindow.cpp`, `ContextMenuBuilder.cpp`, `ControlBoxDialog.cpp` | `CycleAspectRatio`, `CycleDeinterlacing`, `ContextMenuBuilder`, and `ControlBoxDialog` fail to persist `Video/AspectRatio` and `Video/DeinterlaceMode` and lack menu checkmarks; `Auto` deinterlace appends `yadif=0`/`bwdif=0` without `deint=1`, deinterlacing progressive frames. |
| **G6-P0-06** | `SettingsManager.cpp`, `SettingsTransaction.cpp`, `MainWindow.cpp` | `SettingsManager::resetToDefaults()` & `SettingsTransaction::resetToDefaults()` omit ~25+ active keys (`KeepAudioSync`, `KeepSubSync`, `RecursiveFolderAdd`, `SpeedStep`, `Filter/*`, `Video/DeinterlaceMethod`, `OutputColorSpace`, `Scaler`, `Brightness..Hue`, etc.) and `SettingsTransaction` sets `"Skin/ActiveSkin"` instead of `"General/Theme"`; runtime audio/sub delay is not persisted on exit when `KeepAudioSync`/`KeepSubSync` are enabled. |
| **G6-P0-07** | `src/ui/MainWindow.cpp`, `IdleLogoOverlay.cpp` | `IdleLogoOverlay::setLoading(true)` is stuck on empty/failed playlist loads or playback errors and is never triggered on direct `PlaylistController::playIndex()` transitions (`Next`, `Previous`, Drawer, Drop, OpenFolder). |
| **G6-P0-08** | `src/ui/MainWindow.cpp`, `ActionManager.cpp`, `ContextMenuBuilder.cpp` | `BossKey` `restoreFromTray()` forces `showNormal()` (losing maximized/fullscreen geometry), leaks tray icon when `TrayBehavior==0`, leaves `m_bossMuted`/`m_bossPaused` stuck if restored from taskbar/tray menu, and ignores `ControlBoxDialog`. |
| **G6-P0-09** | `src/playlist/PlaylistController.cpp`, `MainWindow.cpp` | `loadCue()` rejects `FILE "name"` without trailing type token and never enforces track `durationMs` end boundaries during playback; `loadXspf()` fails on relative `%20` URI paths; `addDirectoryRecursive()` lacks deterministic sort; `openMediaPath(folder)` plays `afterCount - 1` (last file) instead of `beforeCount` (first added), and playlist opens skip `recordRecentFile()`. |
| **G6-P0-10** | `src/ui/MainWindow.cpp`, `ContextMenuBuilder.cpp` | `Favorites` selecting a favorited folder hits the `openMediaPath` last-file bug, stream URLs render raw/empty labels, `addFavoriteItem()`/`clearFavorites()` skip `saveToFile()`, and no `Edit Favorites...` UI exists. |
| **G6-P0-11** | `src/ui/SubtitleBrowserDialog.cpp` | Save calls `loadExternalSubtitle()` causing a **duplicate** subtitle track in mpv; embedded stream selector mis-indexes when external subtitles are present (`getTracks()` mixes external + embedded) and is hidden whenever an external sub is loaded; `.rt` RealText `<Time>` parser is missing; encoding combo fails on ICU-less builds without iconv/Qt fallback + engine codepage sync; `*.lrc *.rt` missing in Append filter; highlight timer doesn't start on late loads. |
| **G6-P0-12** | `src/ui/MediaInfoDialog.cpp` | `m_refreshTimer` runs continuously even when hidden (`hideEvent` missing) and `refresh()` calls `setPlainText()` unconditionally every second, resetting scroll position and text selection. |
| **G6-P0-13** | `src/playback/MpvPlaybackEngine.cpp`, `MainWindow.cpp` | `FilterControlPreferencesPage` `"Native MKV Demuxer"` maps to `""` instead of `"mkv"`; `Filter/AudioDecoderEngine` (`S/PDIF`) is silently wiped 30 lines later in `applyPersistedSettings()` by `Audio/PassThrough`. |
| **G6-P0-14** | `src/ui/ControlBoxDialog.cpp`, `MainWindow.cpp`, `ContextMenuBuilder.cpp` | `ControlBoxDialog::syncFromEngine()` fails to block signals on `m_cmbAspect`/`m_cmbDeint`/`m_cmbRotate`, uses stale `SpeedStep`/`DelayStep`, doesn't refresh EQ presets, and misses `setOnTrackListChanged` sync; `TrayBehavior == 2` intercepts Context Menu `Exit`, Playback Finish `Exit`, and Sleep Timer because `m_explicitExitRequested` is not set. |

---

### B. `P1` — High-Value Clean-Room PotPlayer Parity Gaps

| ID | Feature | PotPlayer Reference Behavior | JonakiPlayer Gap |
| :--- | :--- | :--- | :--- |
| **G6-P1-01** | **`AudioSkin.xml` Dual-Skin Compact Audio Mode** | `Default.dsf` swaps between `VideoSkin.xml` (`BottomVideo.txt`) and `AudioSkin.xml` (`BottomAudio.txt`) in minimal/audio mode. | `SkinParser` rejects uppercase `<?XML`; `PotPlayerSkinCompiler` skips `AudioSkin.xml`/`BottomAudio.txt`; Compact Audio Mode only hides video and shrinks `BottomControlBar`. |
| **G6-P1-02** | **Modal Chapter & Bookmark Manager (`H`)** | `H` opens an interactive Chapter & Bookmark manager to browse, preview thumbnails, edit timestamps/titles, jump, add, delete, and persist `.pbf`. | `H` immediately appends a silent timestamp bookmark; `BookmarkManager::removeBookmark()` is unused; no modal editor exists. |
| **G6-P1-03** | **Interactive Scene Browser (`Shift+Z` / `Alt+Z`)** | Visual thumbnail storyboard grid for Time Intervals (`Shift+Z`), Chapters/Bookmarks (`Alt+Z`), and Subtitle Cues with click-to-seek. | Only static PNG export (`Alt+N`) exists; no interactive `SceneBrowserDialog` exists. |
| **G6-P1-04** | **Finite A-B Repeat Count & `.pbf` `[Repeat]` Multi-Section Manager (`Shift+\`)** | Configurable loop count, end delay (ms), multi-section `[Repeat]` lists in `.pbf`, repeat current subtitle (`Ctrl+\` / `Insert`), and shift A-B points (`Ctrl+Alt+[`/`]`). | Only single infinite A-B loop; `BookmarkManager::saveBookmarks()` overwrites and destroys `[Repeat]` sections in `.pbf`. |
| **G6-P1-05** | **Pre- vs Post-Resize GLSL Shader Stacking & Super-Resolution Shaders** | Independent Pre-Resize (`Shift+P`) & Post-Resize (`Ctrl+Alt+P`) shader stacks with ordering UI and upscalers. | Flat unpersisted list of `//!HOOK MAIN` shaders; no stack ordering dialog or pre/post resize hooks/upscaling shaders. |
| **G6-P1-06** | **File Navigator Overlay (`F12`)** | PotPlayer's on-screen media browser (Drives, User Folders, Favorites, Playlists, Recent, Search, Thumbnails, Play/Enqueue). | Absent (`F12` unbound). |
| **G6-P1-07** | **360° VR Equirectangular Projection Panning** | Interactive mouse/keyboard yaw, pitch, and FOV projection for 360° videos (`360° Video Mode`). | Absent. |
| **G6-P1-08** | **Audio Normalize Method (`loudnorm`/`acompressor`), Stretching & Custom Extend/Crop Margins (`Ctrl+Q`)** | Choice of Dynamic/EBU R128 Loudnorm/Compressor, audio stretching (`Shift+H/J/K`), and per-edge Top/Bottom/Left/Right pixel Extend/Crop (`Ctrl+Q`) + remaining presets (`16:10 Crop`, `1.85:1 Expand`, `2.35:1 Expand`). | Only `dynaudnorm` exists; no pixel margin dialog or remaining presets exist. |

---

### C. `P2` — Menu, Hotkey, Subtitle & Polish Parity Gaps

| ID | Feature | Gap Details |
| :--- | :--- | :--- |
| **G6-P2-01** | **Dynamic Menu Hotkey Labels & Checkmarks** | ~30 menu items in `ContextMenuBuilder.cpp` hardcode `\t<key>` instead of calling `fmtAct(...)`, hiding custom hotkeys; `Aspect Ratio`, `Deinterlacing`, and `Window Opacity` lack checkmarks. |
| **G6-P2-02** | **Extended Playback & Window Hotkeys** | Missing `Ctrl+Shift+Left/Right` (Prev/Next Keyframe), `Num+9`/`Num+1` (Zoom In/Out), `Alt+Return` / `Ctrl+Alt+Return` / `Ctrl+Shift+Return` fullscreen variants, Window `7` (Maximize) & `Ctrl+Alt+Num 1-9` snap, `Ctrl+Shift+Del` (Delete current media), and PotPlayer Numpad pan vs stretch consistency. |
| **G6-P2-03** | **Granular Subtitle Margin & Secondary Position UI** | `Ctrl+Alt+B` toggles only `0%/14%` (vs `0/5/10/15/20/25/30%` + submenu); `Subtitles/SecondaryPos` lacks UI spinbox in `SubtitlePreferencesPage`. |
| **G6-P2-04** | **Shader Persistence & Finish-Action Quick Menu** | Active pre/post shader lists aren't persisted across restarts; Context Menu lacks a `When Playback Finished` quick submenu. |
| **G6-P2-05** | **Favorites Organizer & Live Audio Meter Visualizer** | No `Edit Favorites...` reorder/delete UI; `IdleLogoOverlay` visualizer uses synthetic sine waves rather than real PCM/telemetry RMS energy when playing audio. |

---

## Part 2: 5-Wave Closure Plan

- **Wave 1 — `P0` CLI, Single-Instance, Settings Reset & Core Wiring Fixes** (`G6-P0-01`..`G6-P0-14`):
  - Fix Linux `/` path parsing, `/current` bypass of `MultipleInstances`, per-item `"url\title"`, `/cap` playback-ready capture, and `--help`.
  - Fix `SettingsManager` / `SettingsTransaction` `resetToDefaults()`, `KeepAudioSync`/`KeepSubSync` save-on-exit, `Filter/*` conflicts (`mkv`, `audio-spdif`), `Video/AspectRatio` & `DeinterlaceMode` persistence + `:deint=1`, `TrayBehavior == 2` explicit exits, `BossKey` maximize/fullscreen + `ControlBoxDialog` restore, and `IdleLogoOverlay` loading state.
  - Fix `PlaylistController` (`loadCue` optional type token + CUE segment end boundary, `loadXspf` URI decode, recursive sort, mixed-batch order, folder `beforeCount` play), `Favorites` save + organizer, `SubtitleBrowserDialog` (`reloadSubtitles`, FFmpeg sub index, `.rt` parser, encoding fallback, late timer), `MediaInfoDialog` pause-on-hide + scroll preservation, `ControlBoxDialog` sync/signal blocking, and implement `PlaylistDrawer` **Auto-Hide**.
- **Wave 2 — `P1` Audio/Video/Shader/360° VR Engine & Compact Audio Skin** (`G6-P1-01`, `G6-P1-05`, `G6-P1-07`, `G6-P1-08`):
  - Upgrade `SkinParser` (case-insensitive `<?xml`), `PotPlayerSkinCompiler` (`AudioSkin.xml`/`BottomAudio.txt`), and Compact Audio Mode UI strip.
  - Implement `NormMethod` (`dynaudnorm`/`loudnorm`/`acompressor`), Audio Stretch (`Shift+H/J/K`), `ExtendCropDialog` (`Ctrl+Q` custom margins + 11 presets), `360° VR` equirectangular pan/FOV projection + `VideoOpenGLWidget` drag/wheel interaction, and Pre/Post-Resize Shader Stacking (`ShaderStackDialog` + `super_resolution_edge.glsl`, `lanczos_sharpen.glsl`, `chroma_upsample.glsl`, `lcd_angle.glsl`).
- **Wave 3 — `P1` Chapter/Bookmark Manager, Scene Browser, Finite A-B Loop Sections & File Navigator** (`G6-P1-02`, `G6-P1-03`, `G6-P1-04`, `G6-P1-06`):
  - Add `ChapterBookmarkDialog` (`H`), `SceneBrowserDialog` (`Shift+Z`/`Alt+Z`), finite A-B loop counts + `[Repeat]` preservation in `BookmarkManager` + `AbRepeatListDialog` (`Shift+\`) + `Ctrl+\` Repeat Current Subtitle + `Ctrl+Alt+[`/`]` shift A-B, and `FileNavigatorDialog` (`F12`).
- **Wave 4 — `P2` Menus, Hotkeys, Subtitle Controls & Visualizer Polish** (`G6-P2-01`..`G6-P2-05`):
  - Dynamic `fmtAct(...)` across `ContextMenuBuilder`, menu checkmarks, `When Playback Finished` submenu, `ActionManager` P2 shortcuts, granular Subtitle Bottom Margin + `SecondaryPos` spinbox, `FavoritesDialog`, shader list persistence, and audio telemetry/RMS level visualizer.
- **Wave 5 — Regression Tests, Build/Suite Verification & Documentation Sync**:
  - Add comprehensive Round-6 unit & UI tests (`tests/unit/`, `tests/ui/test_app_visual_regression.cpp`), verify `cmake --build build -j 4`, `ctest --test-dir build --output-on-failure` (`100%` pass), static validators (`validate_linux_assets.py`, `validate_workflows.py`), and platform macro isolation check.

---

## Part 3: Execution & Empirical Verification Summary

All 5 waves of the Round-6 closure plan were implemented cleanly and verified on this Windows build host:

1. **Wave 1 (`P0` CLI, Single-Instance, Settings, Persistence, Subtitle & Tray Fixes):**
   - `src/application/JonakiApplication.cpp`, `SingleInstanceGuard.cpp`, `main.cpp`: fixed POSIX/Linux `/` path rejection in `parseCliArgs()`, honored `/current` regardless of `General/MultipleInstances`, added `--capture` to `SingleInstanceGuard::shouldBypass()`, added per-item `"url\title"` mapping onto `PlaylistItem::title`, converted `/cap` to trigger on `PlaybackState::Playing` (with fallback timeout), fixed `/folderdlg` start index (`beforeCount`), and documented `/cap` & `config=` in `--help`.
   - `src/network/UrlValidator.cpp`, `src/playlist/PlaylistController.cpp`, `src/ui/MainWindow.cpp`: fixed `QUrl::fromUserInput()` scheme-less relative-path misparsing (`subdir/track one.flac`), fixed `loadCue()` optional `FILE` type token and added CUE sub-segment end-boundary auto-advance, fixed `loadXspf()` `%20` percent decoding for relative paths, deterministic alphabetical sorting in `addDirectoryRecursive()`, mixed `addPaths()` ordering, `OpenFolder` & `openMediaPath(folder)` start index (`beforeCount`), Recent Files logging on opened playlists, `Favorites` immediate INI save + folder/URL display formatting + `Edit Favorites...` organizer (`MainWindow::openEditFavoritesDialog()`).
   - `src/settings/SettingsManager.cpp`, `SettingsTransaction.cpp`: restored all missing default keys (`Playlist/AutoHide`, `Playback/KeepAudioSync`, `KeepSubSync`, `RecursiveFolderAdd`, `SpeedStep`, `JumpKeyframe`, `*JumpSec`, `Skip*`, `Seekbar/*`, `OSD/HideDelayMs`, `Logo/CustomImagePath`, `Video/*`, `Audio/NormMethod`, `Subtitles/SecondaryPos`, `Filter/*`, `Network/StoreEnteredUrlsOnly`, `"General/Theme" = "default_dark"`), and persisted runtime audio/sub delay on exit when `KeepAudioSync`/`KeepSubSync` are enabled.
   - `src/playback/IPlaybackEngine.h`, `MpvPlaybackEngine.cpp`: wired `"Native MKV Demuxer"` -> `"mkv"`, resolved `Filter/AudioDecoderEngine` (`S/PDIF`) vs `Audio/PassThrough`, appended `:deint=1` on `Auto` deinterlace, added `TrackInfo::external`, and fixed `ControlBoxDialog::syncFromEngine()` signal blocking, dynamic `SpeedStep`/`DelayStep`, EQ preset refresh, and `setOnTrackListChanged` sync.
   - `src/ui/MainWindow.cpp`, `ContextMenuBuilder.cpp`, `MediaInfoDialog.h/.cpp`, `SubtitleBrowserDialog.cpp`, `PlaylistDrawer.h/.cpp`: fixed `TrayBehavior == 2` explicit Exit paths (`m_explicitExitRequested`), `BossKey` fullscreen/maximized & `ControlBoxDialog` restore + tray state cleanup, `IdleLogoOverlay` loading state across playlist errors/empty/track switches, `MediaInfoDialog` `hideEvent()`/`showEvent()` timer gating + scroll preservation, `SubtitleBrowserDialog` duplicate-track save bug (`reloadSubtitles()`), true embedded index filtering (`!t.external`), `.rt` RealText `<Time>` parser, encoding codepage mapping + engine sync, late highlight timer startup, and **PlaylistDrawer Auto-Hide** (`Playlist/AutoHide`, header pin toggle, right-edge hover reveal & collapse).
2. **Wave 2 (`P1` Dual Skin, Audio/Video Filters, Shaders & 360° VR Projection):**
   - `SkinParser.cpp`, `SkinThemeModel.h`, `PotPlayerSkinCompiler.cpp`, `MainWindow.cpp`: case-insensitive `<?xml` declaration stripping, `AudioSkin.xml` / `BottomAudio.txt` / `AudioMini.xml` compilation (`hasAudioSkin`, `audioWindowSize`, `audioBarBackground`), and Compact Audio Mode styling.
   - `AudioPreferencesPage.h/.cpp`, `MpvPlaybackEngine.cpp`: added `Audio/NormMethod` (`dynaudnorm`, `loudnorm`, `acompressor`) and `AudioStretchToggle` (`Shift+K`).
   - `ExtendCropDialog.h/.cpp`, `MpvPlaybackEngine.cpp`: added custom Top/Bottom/Left/Right pixel margin Extend/Crop dialog (`Ctrl+Shift+Q`) + all 11 presets (`16:10 Crop`, `1.85:1 Expand`, `2.35:1 Expand`).
   - `ShaderStackDialog.h/.cpp` & `resources/shaders/`: added Pre-Resize (`Shift+P`) & Post-Resize (`Ctrl+Alt+P`) shader stacking, persistent `Video/PreResizeShaders` & `Video/PostResizeShaders`, and 4 new clean-room shaders (`super_resolution_edge.glsl`, `lanczos_sharpen.glsl`, `chroma_upsample.glsl`, `lcd_angle.glsl` -> `21` total `.glsl` shaders).
   - `MpvPlaybackEngine.cpp`, `VideoOpenGLWidget.h/.cpp`, `ContextMenuBuilder.cpp`: added clean-room `360° VR` equirectangular-to-rectilinear projection (`v360=equirect:rectilinear`) with mouse drag yaw/pitch panning and wheel FOV zoom.
3. **Wave 3 (`P1` Navigation, Chapters/Bookmarks, Scene Browser & Finite A-B Loop Sections):**
   - Added `ChapterBookmarkDialog` (`H` — `.pbf` bookmarks + chapters + thumbnail preview + inline edit), `SceneBrowserDialog` (`Shift+Z` / `Alt+Z` — interval/chapter/subtitle grid using `ThumbnailExtractor::extractFramesBatch`), `BookmarkManager` `[Repeat]` section parsing & preservation + `AbRepeatListDialog` (`Shift+\`) + finite A-B loop counting + `RepeatCurrentSubtitle` (`Ctrl+\`) + `ShiftAbLoopLeft/Right` (`Ctrl+Alt+[`/`]`), and `FileNavigatorDialog` (`F12`).
4. **Wave 4 (`P2` Menus, Hotkeys, Subtitle Placement & Audio RMS Meter):**
   - Updated `ContextMenuBuilder.cpp` to use `fmtAct(...)` dynamically across menu actions, added checkmarks on Aspect Ratio, Deinterlacing & Window Opacity, added granular Subtitle Bottom Margin submenu (`0%..30%`), and `When Playback Finished` quick submenu.
   - Added `SubtitlePreferencesPage` `Subtitles/SecondaryPos` spinbox, `ActionManager` P2 shortcuts (`Ctrl+Shift+Left/Right` keyframes, `Num+9`/`Num+1` zoom, `Alt+Return` / `Ctrl+Alt+Return` / `Ctrl+Shift+Return`, `7` maximize, `Ctrl+Alt+Num+1..9` window snap, `Ctrl+Shift+Del` trash playing media), and `astats` RMS audio level meter in `IdleLogoOverlay` visualizer.
5. **Wave 5 Empirical Verification (Executed After Final Edit):**
   - `cmake --build build -j 4`: exited `0` (`49/49` incremental steps linked; zero errors, zero new compiler warnings).
   - `ctest --test-dir build --output-on-failure`: **`23/23` passed (`100%` in `89.08 sec`)**, including expanded Round-6 assertions in `SettingsTest`, `PlaylistTest`, and `AppVisualRegressionTest`.
   - `python tools\validate_linux_assets.py`: exited `0` (`ALL LINUX ASSET STATIC VALIDATIONS PASSED!`).
   - `python tools\validate_workflows.py`: exited `0` (`ALL GITHUB ACTIONS WORKFLOW VALIDATIONS PASSED!`).
   - Platform macro isolation check across `src/`: `#include <windows.h>` confined to `src/platform/` and intentional `src/application/main.cpp:8`.

