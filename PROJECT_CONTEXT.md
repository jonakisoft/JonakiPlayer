# PROJECT_CONTEXT.md — Primary Project Context

> **Last Updated:** 2026-12-14  
> **Status:** Milestone M10 COMPLETED + Rounds 1–6 PotPlayer Gap Closure Implemented & Verified (`23/23` CTest Targets Passing)

---

## 1. What is JonakiPlayer?

JonakiPlayer is an autonomous, clean-room, cross-platform reimplementation of **Daum/Kakao PotPlayer** targeting Windows 10/11 and Linux (X11 & Wayland). Its mission is to deliver the full PotPlayer desktop user experience — including its skin engine, frameless title bar, timeline controls, multi-track audio/subtitle switching, playlist sidebar, detailed preference tree, and keyboard/mouse configuration — powered by modern C++20, Qt 6, CMake, libmpv, and FFmpeg.

---

## 2. Current Development Stage & Milestones

- **Active Milestone:** **M10 — Packaging & Cross-Platform Release Engineering (COMPLETED)**
- **Completed Waves in M10:**
  - **Wave 10.1 — Application Release Readiness:** Single-source versioning (`0.1.0`), `AppPaths` 3-tier routing (`portable.flag`, local INI, `AppDataLocation`), developer path elimination, Windows application manifest (`PerMonitorV2`), cross-platform single-instance IPC (`SingleInstanceGuard`), and `ReleaseReadinessTest` (#23 in CTest).
  - **Wave 10.2 / 10.2b — Windows Portable Refinement & Installer Engineering:** Root `LICENSE` (GPL-3.0), `THIRD_PARTY_NOTICES.txt`, canonical staging pipeline (`stage-windows-x64`), portable ZIP distribution with standard Deflate compression (`JonakiPlayer-0.1.0-windows-x64-portable.zip`), Inno Setup 6 installer (`JonakiPlayer-0.1.0-windows-x64-setup.exe`), `SHA256SUMS.txt`, and native PowerShell `Expand-Archive` lifecycle verification.
  - **Wave 10.3 — Linux Desktop Integration, CMake Install Rules, CPack DEB & AppImage Recipe:** Standard reverse-DNS ID (`org.jonakiplayer.JonakiPlayer`), `setDesktopFileName`, 7 hicolor PNG icon sizes, AppStream 1.0 metadata, CMake `GNUInstallDirs`, clean Linux RPATH hygiene, CPack DEB configuration with dynamic `shlibdeps`, AppImage build recipe, and package verification script.
  - **Wave 10.4 — Cross-Platform CI, Automated Release Pipeline & Remote CI Verification:** Hardened Windows packaging scripts for CI runners, created `.github/workflows/windows-ci.yml`, extended `.github/workflows/linux-ci.yml` with Debian 12 Bookworm container and Ubuntu 22.04 AppImage jobs, authored `.github/workflows/release.yml` draft release pipeline, and validated workflow YAML syntax/LF.
  - **Wave 10.5 — Release Documentation, Final Local Verification & M10 Closure:** Canonical URL alignment to `https://github.com/jonakisoft/JonakiPlayer`, root `CHANGELOG.md` (v0.1.0), user guide `docs/user-guide/installation-and-usage.md`, release notes `docs/releases/v0.1.0-release-notes.md`, `README.md` refresh, rebuilt binary with current Git commit SHA, 23/23 CTest pass (100%), standalone package verification suite passed (100% on isolated PATH), and `git fsck --full` clean.
- **Overall Progress:** Milestones M0 through M10 COMPLETED and verified. 23/23 CTest targets passing 100%.

### Milestone Schedule Summary

| ID | Milestone Name | Status | Deliverables |
|---|---|---|---|
| **M0** | Project Initialization & Environment | **Completed** 🟢 | REA & GSD verified, repo initialized, toolchain ready |
| **M1** | PotPlayer Reconnaissance & Evidence | **Completed** 🟢 | Complete string, skin, and command catalog |
| **M2** | Architecture & Playback Foundation | **Completed** 🟢 | Qt6 + libmpv core playback window and event loop |
| **M3** | Main Interface Reconstruction | **Completed** 🟢 | PotPlayer skin renderer, frameless frame, timeline, controls |
| **M4** | Playlist & Interaction System | **Completed** 🟢 | Playlist drawer, drag-drop, hotkeys, mouse gestures |
| **M5** | Subtitle Engine & OSD System | **Completed** 🟢 | SRT, ASS/SSA rendering, styling, delay adjustment, OSD |
| **M6** | Audio & Video Processing | **Completed** 🟢 | Equalizer, dynaudnorm, deinterlacing, aspect ratio |
| **M7** | Advanced Features & Remediation | **Completed** 🟢 | Streaming URLs, capture safety, HWDEC selection, preferences |
| **M8** | Skin Engine Fidelity & Unified Theming | **Completed** 🟢 | Common IR, 9-patch engine, 3 native themes, Preferences UI, standalone packaging |
| **M9** | Stability, Performance & Hardening | **Completed** 🟢 | Teardown lifecycle, corrupted media resilience, telemetry baselines, subsystem hardening |
| **M10** | Release Engineering & Cross-Platform Distribution | **Completed** 🟢 | Single-source versioning, portable ZIP, Inno Setup installer, Linux packaging, CI |

---

## 3. Technology Stack & Architecture

- **Core Language:** C++20 standard (`std::span`, `std::format`, concepts, ranges).
- **UI Framework:** Qt 6 (Widgets, Gui, Network, Svg).
- **Playback Backend:** `libmpv` (C API, render context, hardware acceleration).
- **Format Demuxing & Audio/Video Tooling:** FFmpeg (`avformat`, `avcodec`, `avutil`).
- **Reverse Engineering:** REA (`rea@6.8.0`, Antigravity MCP integration).
- **Execution & Orchestration:** GSD (`toonight/get-shit-done-for-antigravity`).

---

## 4. Key Technical Decisions (TDRs)

1. **Clean-Room Engineering:** All UI code, state management, and configuration engines are independently implemented. No copyrighted binaries or code from Daum/Kakao PotPlayer are incorporated into the repository.
2. **Skin Engine Strategy:** PotPlayer uses `.dsf` files which are standard zip archives containing XML definitions (`AudioSkin.xml`, `BottomVideo.txt`, `ChildSkin.xml`) and spritesheets (`Main.png`, `Control.png`). We will implement an open-source `SkinRenderer` in Qt that parses these XML layouts and paints buttons and slices accordingly.
3. **Decoupled Architecture:** The playback backend (`libmpv`) is isolated behind a clean C++ abstract interface (`IPlaybackEngine`), ensuring UI and settings are not hardcoded to mpv properties.
4. **Toolchain on Windows:** Utilizing MSYS2 MinGW-w64 toolchain (GCC 14 / Clang) providing native Qt6, libmpv, FFmpeg, and CMake packages, complemented by MSVC compatibility.

---

## 5. Active Work & Next Actions

1. Milestones M0–M10 are complete; post-M10 PotPlayer gap audit (`docs/feature-parity/potplayer-gap-audit-and-improvement-plan.md`) and Phases A–D remediation (v0.1.2) are implemented and verified locally via `23/23` CTest (100% pass), CLI smoke checks, Linux asset & workflow validators, and Windows staging:
   - **Phase A (Preference Wiring & Sync):** Shared EQ presets (`AudioPresets.h`), unified saturation scaling (`VideoColorUtils.h`), live `m_lblActiveHwdec` readout, startup window size/position restore, tooltip toggle, `JumpKeyframe`, `PreventScreenSaver`, `AutoAddSimilarFiles`, `RepeatMode` two-way sync, OSD codec/time toggles, `NetworkCacheKb`, `MultiThreadDecoding`, `ColorRange`, and persistent `.dsf` skin extraction (`<appDataDir>/skins/`).
   - **Phase B (Core Features):** Seekbar chapter ticks & `demuxer-cache-duration` buffer bar, FFmpeg hover thumbnails (`ThumbnailExtractor`), Jump-to-Time (`G`), Media/System Info dialog (`Ctrl+F1`), secondary subtitles (`secondary-sid`), subtitle reload (`Ctrl+Alt+Y`), extended `CaptionStyle`, audio output device enumeration/routing, S/PDIF passthrough, and `Load External Audio...` (`audio-add`).
   - **Phase C (Playlist, Hotkeys & CLI):** Multi-tab persistent `.dpl` playlist albums, duration column, multi-select `Del`, `.m3u` export, sort modes, editable 65+ action `ActionManager` + `[Hotkeys]` INI persistence, Win32 `WM_APPCOMMAND` media keys, and `/current`, `/insert`, `/autoplay`, `/sort`, `/randomize`, `/clipboard`, `/folderdlg`, `/aud=`, `/user_agent=`, `/referer=`, `/headers=`, `/title=`, `/volume=`, `-` (`stdin`) CLI options.
   - **Phase D (Shaders, Transforms, Capture & Bookmarks):** Six clean-room GLSL shaders (`resources/shaders/`), `S` shader cycling, H/V flip & stretch, sequential capture (`Ctrl+G`), `stream-record`, `.pbf` bookmarks (`BookmarkManager`), Subtitle Browser (`Alt+E`), opacity/tray/Desktop Mode, and expanded context menus.
2. Round-2 PotPlayer gap closure (`docs/feature-parity/potplayer-gap-audit-round2.md`, Waves 1–4) completed and verified locally (`23/23` CTest 100% pass): transparent RGBA app/hicolor icons, remaining preference wiring (`Fit to Video Size`, `OSD/DurationMs`, `LanguagePriority`->`slang`, `DelayStep`, `Video/ResizeMethod`, `Audio/ExpandStereo`, `Filter/*`), unified `ActionManager` dispatch with cleared-hotkey & keypad separation, Custom Window Size (`0`), `ClosePlayback` (`F4`), `ReopenLast` (`Ctrl+Y`), Control Box 10-band EQ + Custom EQ Presets + 6 `AudioEffects`, 12 stackable GLSL shaders + `FilterManagerDialog` (`Ctrl+F`), capture format/Save As/4x4 Thumbnail Sheet (`Alt+N`), Playback Queue (`Alt+Q`) + Playlist sorting/actions, embedded Subtitle Browser + `.sub`/`.smi` + `.srt` export + `Copy Current Subtitle` (`Ctrl+Shift+C`), Finish/Sleep Timer (`Ctrl+Alt+A`), audio-only cover art + Compact Audio Mode (`Alt+M`), and `src/platform/` (`PlatformScreensaver`, `PlatformWindowHelper`).
3. Round-3 PotPlayer gap closure (`docs/feature-parity/potplayer-gap-audit-round3.md`, Waves 1–5) completed: resume-position flush on window close, numeric hotkey (`0`–`9`) INI string persistence, unified CLI + `MPV_EVENT_FILE_LOADED` pending `/seek=`/`/sub=`/`/aud=` queuing, `Window/Opacity` & 4-mode `Window/OnTop`, `CorrectAspectOnCapture` display scaling, `VideoDecoderPriority`/`AudioDecoderEngine` wiring, non-blocking `ThumbnailExtractor::extractFramesBatch()` contact sheet, synced `ContextMenuBuilder` dynamic hotkeys, subtitle `sub-codepage` + `sub-ass-override` + live style hotkeys + browser encoding/FPS conversion/merge, video `Extend/Crop`, `3D`, HDR tone-mapping, Audio PreAmp/Pitch/SampleRate, `.dsf` palette/slider/titlebar sprite rendering, seekbar `.pbf` bookmark markers, expanded media extensions + async playlist duration probing + item edit/dedupe, and complete `src/platform/` isolation (`PlatformSystemInfo`, `MprisController`).
4. Round-4 PotPlayer gap closure (`docs/feature-parity/potplayer-gap-audit-round4.md`, Waves 1–5) completed & verified (`23/23` CTest 100% in `92.76s`, Linux asset & workflow validators passing): `"Default"`/`"default"` aspect normalization, `m_recording` reset lifecycle, `PlaylistController` model-mutation index/queue reconciliation, `SettingsManager` UTF-8 path I/O + `[General]` defaults + `SettingsTransaction::exportToFile()` unification + Preferences `Import Settings...`, `ControlBoxDialog` subtitle persist + Video/Audio/Subtitle/Playback completeness, Audio Visualization modes (`Off`, `Spectrum Bars`, `Waveform`, `Floating Peak Bars`), Auto-Skip Intro/Outro & Chapters (`Shift+'`, `'`), Sequential Capture config + Audio-Only Recording (`Shift+G`), `MultipleInstances` early load, Minimize/Close to Tray (`TrayBehavior`), `Seekbar/*` toggles, `OSD/HideDelayMs`, expanded Mouse Wheel actions, Win32 `RegisterHotKey` global media keys, `OpenUrlDialog` collapsible HTTP headers + `ftp/ftps/dav/davs/udp/rtp/smb` support, drag-drop subtitles/URLs + `Ctrl+V` paste open, `.pls`/`.asx`/`.wpl` playlists + multi-file `getOpenFileNames()`, `PlaylistDrawer` Trash (`Shift+Del`)/Rename/Copy/Paste/New-Instance, `MediaInfoDialog` HDR/filters/1s refresh/export, `SubtitleBrowserDialog` direct `Save (Alt+S)` + `Save as Video Name`, `Alt+Shift+L` secondary sub cycle, `snapWindowToScale()` DAR fix, `Shift+Tab` Short Info OSD, and Window Center/Grow/Shrink actions.
5. Round-5 PotPlayer gap closure (`docs/feature-parity/potplayer-gap-audit-round5.md`, Waves 1–5) completed & verified (`23/23` CTest 100% in `93.11s`, `17` clean-room GLSL shaders, Linux asset & workflow validators passing): `vid="auto"` audio-recording lifecycle reset + mutually exclusive menu checkmarks, unconditional `closeEvent()` INI save + persisted `Playback/FinishAction`, `ControlBoxDialog` Extend/Crop & 3D string alignment + `syncControlBox()` syncing, taskbar `TrayBehavior` minimize handling, `Logo/ShowOnLoad` hook, HTTP header leak fix (`m_httpOptionsArmed`), windowed `Esc` ActionManager pass-through, Audio Effects/PreAmp/Channel hotkeys, Deinterlace algorithm (`Yadif`/`Bwdif`/`Bob 2x`) + Output ColorSpace + Scaler + FFmpeg `VideoEffects` (`Ctrl+B/R/H/N/L`), 5 new GLSL shaders, `SubtitleBrowserDialog` embedded track switcher + `.lrc`/`.rt` + cue navigation (`Home`/`End`/`Ctrl+Home`) + H-align + `SecondaryPos`, Chapter `Ctrl+PgUp/PgDn` + Middle/30s-end jumps + Speed presets/step, `.cue` CUE-sheet & `.xspf` playlists + `Remove Unselected`/`Sort by Path`, `Album / Favorites`, `BossKey`, dynamic Tray menu/tooltip, CLI `/cap` + `"url\title"`, seekbar chapter-title hover tooltips, custom subtitle color picker, and custom idle logo image option.
6. Round-6 PotPlayer gap closure (`docs/feature-parity/potplayer-gap-audit-round6.md`, Waves 1–5) completed & verified (`23/23` CTest 100% in `89.08s`, `21` clean-room GLSL shaders, Linux asset & workflow validators passing): fixed Linux `/` CLI path rejection, `/current` override of `MultipleInstances`, per-item `"url\title"` & playback-ready `/cap`, `UrlValidator` scheme-less relative-path handling, `loadCue` optional type token + track end boundaries, `loadXspf` percent decoding, deterministic folder sort, `OpenFolder` first-item start, `Favorites` persistence & `Edit Favorites...`, `SettingsManager`/`SettingsTransaction` `resetToDefaults()` completeness & `KeepAudioSync`/`KeepSubSync` save-on-exit, `Native MKV Demuxer` & `S/PDIF` conflict resolution, `:deint=1` auto deinterlacing, `ControlBoxDialog` sync, `TrayBehavior == 2` explicit Exit, `BossKey` fullscreen/max/ControlBox restore, `MediaInfoDialog` hide gating & scroll preservation, `SubtitleBrowserDialog` save/encoding/embedded-index/`.rt` fixes, `PlaylistDrawer` Auto-Hide, `AudioSkin.xml` dual-skin Compact Audio Mode, `Audio/NormMethod` (`dynaudnorm`/`loudnorm`/`acompressor`) & pitch-preserved stretch (`Shift+K`), `ExtendCropDialog` pixel margins (`Ctrl+Shift+Q`), Pre/Post-Resize Shader Stacking (`Shift+P`/`Ctrl+Alt+P`) + 4 new upscaling/LCD shaders, `360° VR` equirectangular mouse/wheel projection, `ChapterBookmarkDialog` (`H`), `SceneBrowserDialog` (`Shift+Z`/`Alt+Z`), finite A-B loop counts + `[Repeat]` preservation + `AbRepeatListDialog` (`Shift+\`), `FileNavigatorDialog` (`F12`), dynamic `ContextMenuBuilder` hotkeys/checkmarks, P2 window/keyframe shortcuts, `Subtitles/SecondaryPos` spinbox, and `astats` audio RMS visualizer feed.
7. Round-7 PotPlayer gap closure (`docs/feature-parity/potplayer-gap-audit-round7.md`, Waves 1–5) completed & verified (`23/23` CTest 100% in `86.41s`, Linux asset & workflow validators passing, platform macro isolation clean): fixed `VideoFxDeblock` (`Ctrl+Shift+D`) duplicate hotkey + `ActionManager::findHotkeyConflicts()`, deferred `Audio/OutputDevice` preservation in `AudioPreferencesPage`, `Startup/DefaultVolume` `0..200%`, `PlaylistDrawer` popup/modal `leaveEvent` guard + `Ctrl+S` filter focus + `Ctrl+Z` undo + played-item badge, stage-separated GLSL `PREKERNEL`/`OUTPUT` cache rewriting + preserved `PreResizeShaders`, finite A-B loop reset/reactivation + sequential `[Repeat]` section advancement & `delayMs` runtime pause, `ExtendCropDialog` `(Ctrl+Shift+Q)` persistence/revert + `ControlBoxDialog` `"Custom"` launch, `FileNavigatorDialog` `Enter`/Backspace navigation, unified `Audio/PitchCorrection`, CUE `ResumeStore` isolation & remaining last-track duration + async cue settle guard, deferred `DeleteCurrentMedia` retry + `.pbf` cleanup, in-place `FullscreenKeepRatio`/`Stretch` + `setScreen()`, active sub stream + delay in cue jumps/`SceneBrowserDialog` (120 items), editable `ChapterBookmarkDialog` timestamps + URL bookmarks, `AudioSkin` `WidthLimit`/`HeightLimit` + compact bar tint preservation, `TrayBehavior == 3` taskbar minimize, top-level Subtitle Save (`Alt+S`) / Save as Video Name (`Ctrl+Shift+S`) / Convert FPS, `Capture/FilenameTemplate`, Preferences hotkey filter/conflict banner, `TouchTop/TouchBottom` skin metadata + `Skin/TouchMode`, `Playback/RestoreLastPlaylist`, `Recent Folders` + `CopyMediaPath`, `Logo/RandomOnLoad` + `Logo/CustomBgColor`, `Ctrl/Alt+Drag` canvas gestures, and sibling-window magnetic snapping in `PlatformWindowHelper`.
8. External release gates remaining (Phase E): Linux native Wayland/X11 desktop validation, remote GitHub Actions CI run inspection, and 2-hour continuous soak test.

---

## 6. Critical Constraints & Guidelines

- **Planning Lock:** No substantial production code before `.gsd/SPEC.md` is `FINALIZED`.
- **Atomic Commits:** Every task must be verified with output or tests before committing.
- **Cross-Platform:** No Windows-specific API calls without abstraction (`src/platform/`).
