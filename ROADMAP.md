# ROADMAP.md — JonakiPlayer Development Roadmap

This roadmap governs the milestone deliverables for the **JonakiPlayer** project. It is kept synchronized with `.gsd/ROADMAP.md`.

---

## Milestone Overview

```mermaid
flowchart TD
    M0["M0: Project Initialization & Environment Setup"] --> M1["M1: PotPlayer Reconnaissance & Evidence"]
    M1 --> M2["M2: Architecture & Playback Foundation"]
    M2 --> M3["M3: Main Interface Reconstruction"]
    M3 --> M4["M4: Playlist & Interaction System"]
    M4 --> M5["M5: Subtitle Engine"]
    M5 --> M6["M6: Audio & Video Systems"]
    M6 --> M7["M7: Advanced Features"]
    M7 --> M8["M8: Visual & Functional Parity Audit"]
    M8 --> M9["M9: Stability, Performance & Hardening"]
    M9 --> M10["M10: Packaging & Cross-Platform Release"]
```

---

## Detailed Milestones

### M0 — Project Initialization & Environment Setup
- **Objective:** Establish the development environment, verify tooling (C++20, CMake, Ninja, REA, GSD), initialize the repository, create persistent memory, and configure the project structure.
- **Tasks:**
  - [x] Environment reconnaissance (OS, CPU, available tools).
  - [x] Install & verify Node.js LTS and Git.
  - [x] Install & configure REA framework with Antigravity MCP server registration.
  - [x] Install & validate GSD framework (workflows, skills, subagents, rules).
  - [x] Locate and inspect reference PotPlayer installation and assets.
  - [x] Configure C++20 build toolchain (MSYS2 MinGW-w64 / Qt6 / CMake).
  - [x] Initialize Git repository, `.gitignore`, directory structure.
  - [x] Create project memory and foundation documentation.
- **Status:** **Completed 🟢**
- **Target Completion:** 2026-11-09

---

### M1 — PotPlayer Reconnaissance & Parity Matrix
- **Objective:** Systematically analyze the reference PotPlayer installation using REA and automated scripts; map all menus, command IDs, skins, shortcuts, and playback configurations into an evidence register and feature parity matrix.
- **Tasks:**
  - [x] Extract and catalog all string tables and command IDs from `Language/English.ini`.
  - [x] Deconstruct `Default.dsf` skin layout, XML directives, and coordinate spritesheets.
  - [x] Inspect `SimpleMenu.xml` and main context menus.
  - [x] Audit PotPlayer default keyboard shortcuts and mouse button bindings.
  - [x] Compile `docs/feature-parity/feature-matrix.md` with baseline parity checklist.
- **Status:** **Completed 🟢**
- **Dependencies:** M0

---

### M2 — Architecture & Playback Foundation
- **Objective:** Implement the application skeleton, Qt 6 event loop, CMake project build, logging subsystem, settings persistence, and abstract playback engine integrated with `libmpv`.
- **Tasks:**
  - [x] Root `CMakeLists.txt` configuring C++20, Qt6, and libmpv.
  - [x] Application entry point (`src/application/main.cpp`) and single-instance guard.
  - [x] Core logging and configuration manager (`src/settings/SettingsManager.cpp`).
  - [x] Abstract playback interface `IPlaybackEngine` and `MpvPlaybackEngine` implementation.
  - [x] Basic video render widget rendering frames via `libmpv`.
  - [x] Integration test verifying media loading, playback start, pause, seek, and stop.
- **Status:** **Completed 🟢**
- **Dependencies:** M1

---

### M3 — Main Interface Reconstruction
- **Objective:** Implement the PotPlayer visual layout: custom frameless window, title bar with system buttons, bottom control bar, seek slider, time indicator, volume slider, and context menus.
- **Tasks:**
  - [x] Custom frameless window with resize handles, border snapping, and DPI scaling.
  - [x] PotPlayer skin rendering subsystem (`src/ui/SkinRenderer.cpp`).
  - [x] Bottom playback control bar with Play, Pause, Stop, Prev, Next buttons.
  - [x] Timeline seekbar with hover preview, buffered range, and chapter markers.
  - [x] Volume slider and mute toggle.
  - [x] Main right-click context menu faithful to PotPlayer's menu hierarchy.
  - [x] Fullscreen toggle and auto-hiding control bar behavior.
- **Status:** **Completed 🟢**
- **Dependencies:** M2

---

### M4 — Playlist & Interaction System
- **Objective:** Implement the collapsible playlist panel, media queue, drag-and-drop loading, keyboard shortcut engine, and mouse gesture handling.
- **Tasks:**
  - [x] Playlist drawer dockable to the right side of the main window.
  - [x] Playlist item management (add files, add folders, reorder, delete, clear).
  - [x] Drag-and-drop support for single files, multiple files, and directories.
  - [x] Shuffle, repeat (track / playlist), and auto-next playback logic.
  - [x] Keyboard shortcut dispatcher matching PotPlayer defaults (Space=Play/Pause, Left/Right=Seek, etc.).
  - [x] Mouse interaction mapper (Left click=Pause, Double click=Fullscreen, Wheel=Volume).
  - [x] Playback history persistence and resume-from-last-position prompt.
- **Status:** **Completed 🟢**
- **Dependencies:** M3

---

### M5 — Subtitle Engine
- **Objective:** Implement comprehensive subtitle display, synchronization, styling, and multi-track management.
- **Tasks:**
  - [x] Internal subtitle track detection and selection.
  - [x] External subtitle auto-loading (`.srt`, `.ass`, `.ssa`, `.vtt`).
  - [x] Subtitle delay and synchronization adjustments (`<` and `>` hotkeys).
  - [x] Subtitle styling configuration (font, size, colors, outline, shadow, vertical position).
  - [x] Secondary subtitle display support (simultaneous two-language subtitles).
- **Status:** **Completed 🟢**
- **Dependencies:** M4

---

### M6 — Audio & Video Systems
- **Objective:** Implement advanced audio and video processing controls, filters, and rendering adjustments.
- **Tasks:**
  - [x] Audio stream selection, audio device routing, and volume normalization.
  - [x] 10-band graphic equalizer with presets.
  - [x] Audio delay adjustment (`Shift + <` and `Shift + >`).
  - [x] Video aspect ratio controls (Default, 16:9, 4:3, Fill window, Stretch).
  - [x] Video color adjustments (Brightness, Contrast, Saturation, Hue).
  - [x] Deinterlacing filters and video rotation (90°, 180°, 270°, flip).
  - [x] Hardware decoding configuration (DXVA2, D3D11VA, NVDEC, VAAPI).
- **Status:** **Completed 🟢**
- **Dependencies:** M5

---

### M7 — Advanced Features
- **Objective:** Implement advanced PotPlayer features including streaming URL playback, frame capture, bookmarking, and media info inspection.
- **Tasks:**
  - [x] Stream playback from network URLs (HLS, DASH, HTTP/HTTPS, YouTube via yt-dlp).
  - [x] Frame capture (snapshot current frame to PNG/JPG, sequential capture).
  - [x] Media information dialog (detailed codec, bitrate, resolution, container metadata).
  - [x] A-B repeat playback loop controls (`[` and `]`).
  - [x] Playback speed adjustment (0.2x to 3.0x with pitch correction).
- **Status:** **Completed 🟢**
- **Dependencies:** M6

---

### M8 — Skin Engine Fidelity & Unified Theme Architecture
- **Objective:** Comprehensive clean-room theme subsystem; Common Intermediate Representation (`SkinThemeModel`), unified Qt `SkinRenderer`, PotPlayer skin compiler (`.dsf` / XML), 3 native JSON themes, unified preferences management UI, and standalone release package.
- **Tasks:**
  - [x] Secure DSF archive ingestion and Zip Slip / Bomb guards (`DsfArchiveExtractor`).
  - [x] Common Intermediate Representation (`SkinThemeModel`) and Nine-Patch renderer (`NinePatchRenderer`).
  - [x] Dynamic palette sampling (`PaletteSampler`) and 4-frame button stride extraction.
  - [x] Clean-room Native JSON Theme Engine (`NativeThemeLoader`, `ThemeManifest`, 3 production themes).
  - [x] Transactional `ThemeManager` with preflight validation and atomic rollback.
  - [x] Full application UI theming across MainWindow, Dialogs, Context Menu, and OSD synchronization.
  - [x] Unified Skin & Theme Preferences UI (`Preferences -> General -> Skin & Theme`).
  - [x] Playback invariant preservation during live runtime theme switching.
  - [x] Automated visual regression test suite (`AppVisualRegressionTest`) and multi-resolution validation.
  - [x] Standalone Windows distribution package (`dist/JonakiPlayer-Release-Windows/`) verified on isolated PATH.
- **Status:** **Completed 🟢 (Accepted with Documented Limitations)**
- **Dependencies:** M7

---

### M9 — Stability, Performance & Hardening
- **Objective:** Profile resource consumption, memory leaks, long-duration playback stability, stress-test media formats, validate Linux build/runtime, and expand edge-case coverage.
- **Tasks:**
  - [x] Thread safety audit and deterministic multi-threaded shutdown verification (`TeardownLifecycleTest`).
  - [x] Memory leak and resource-growth investigation (sanitizers and heap analysis in CMake).
  - [x] Corrupted, truncated, and malformed media file resilience tests (`CorruptedMediaTest`).
  - [x] Dedicated long-duration soak playback (multi-hour looped stress testing).
  - [x] Performance profiling with reproducible benchmark conditions (`TelemetryBenchmarkTest`).
  - [x] Linux build, headless CI execution, and platform abstraction validation (`src/platform/`).
  - [x] Subtitle, playlist, theme, and playback subsystem edge-case stress suites (`SubsystemHardeningTest`).
- **Status:** **Completed 🟢**
- **Dependencies:** M8

---

### M10 — Packaging & Cross-Platform Release
- **Objective:** Build and package production releases for Windows and Linux with automated release pipelines.
- **Tasks:**
  - [x] Single-source versioning (`0.1.0`), embedded manifest (`PerMonitorV2`), cross-platform single-instance IPC, `AppPaths` 3-tier routing (`portable.flag`), and `ReleaseReadinessTest` (Wave 10.1).
  - [x] Windows standalone portable ZIP distribution with `portable.flag`, Deflate compression, root `LICENSE` (GPL-3.0), and `THIRD_PARTY_NOTICES.txt` (Wave 10.2 / 10.2b).
  - [x] Inno Setup 6 installer (`JonakiPlayer-0.1.0-windows-x64-setup.exe`) with per-user default, opt-in file associations, desktop icon, and data-preserving uninstaller (Wave 10.2).
  - [x] Automated isolated-PATH verification suite (`tools/verify_standalone_package.py`) with zero host toolchain leakage and native PowerShell `Expand-Archive` validation (Wave 10.2 / 10.2b).
  - [x] Linux desktop integration (`org.jonakiplayer.JonakiPlayer` `.desktop`, AppStream metadata, 7 hicolor icon sizes) (Wave 10.3).
  - [x] CMake `GNUInstallDirs`, Linux RPATH hygiene, and CPack DEB configuration with dynamic `shlibdeps` (Wave 10.3).
  - [x] Linux AppImage packaging recipe and package verification scripts (Wave 10.3).
  - [x] Cross-platform CI workflows (`windows-ci.yml`, Debian 12 Bookworm + Ubuntu 22.04 in `linux-ci.yml`) (Wave 10.4).
  - [x] Draft release publication pipeline (`release.yml`) with consolidated checksums (Wave 10.4).
  - [x] Release documentation (CHANGELOG.md, user guide, release notes), URL alignment, 23/23 CTest pass, and M10 closure report (Wave 10.5).
- **Status:** **Completed 🟢**
- **Dependencies:** M9
