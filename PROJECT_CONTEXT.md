# PROJECT_CONTEXT.md — Primary Project Context

> **Last Updated:** 2026-12-13  
> **Status:** Milestone M10 COMPLETED + v0.1.2 PotPlayer Gap Audit & Phases A–D Remediation Verified (`23/23` CTest Targets Passing)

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
2. External release gates remaining (Phase E): Linux native Wayland/X11 desktop validation, remote GitHub Actions CI run inspection, and 2-hour continuous soak test.

---

## 6. Critical Constraints & Guidelines

- **Planning Lock:** No substantial production code before `.gsd/SPEC.md` is `FINALIZED`.
- **Atomic Commits:** Every task must be verified with output or tests before committing.
- **Cross-Platform:** No Windows-specific API calls without abstraction (`src/platform/`).
