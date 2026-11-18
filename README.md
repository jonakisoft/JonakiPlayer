# JonakiPlayer

> Autonomous Cross-Platform PotPlayer Reimplementation for Windows and Linux.

---

## Overview

**JonakiPlayer** is an open-source, clean-room desktop multimedia player architected to faithfully replicate the visual aesthetics, interaction model, workflow mechanics, and feature breadth of **Daum/Kakao PotPlayer** across modern operating systems (Windows 10/11 and Linux).

The project is developed using an evidence-driven engineering approach powered by:
- **REA** ([Reverse Engineer Anything](https://github.com/morluto/rea)) for reference behavior inspection, binary resource auditing, and architectural validation.
- **GSD** ([Get Shit Done for Antigravity](https://github.com/toonight/get-shit-done-for-antigravity)) for rigorous specification, phase planning, atomic task execution, and empirical verification.

---

## Core Principles

- **Visual & Behavioral Fidelity:** Reconstructs the recognizable PotPlayer interface (skins, frameless windowing, timeline seekbar, transport bar, context menus, playlist drawer) without simplifying into generic flat player widgets.
- **Clean-Room Implementation:** No proprietary PotPlayer source code or binary assets are included. All layouts, models, engines, and parsers are independently created based on observable evidence and clean-room specifications.
- **High Performance:** Native C++20 core integrated with `libmpv` and `FFmpeg` for hardware-accelerated playback (DXVA2/D3D11VA/VAAPI/NVDEC), low memory footprint, and low latency.
- **Cross-Platform Abstraction:** Core architecture supports both Windows 10/11 (WASAPI, Direct3D, DWM frameless windowing) and Linux (PipeWire/PulseAudio, Wayland/X11), with platform-specific code isolated in `src/platform/`.

---

## Current Project Status

- **Milestone Progress:**
  - **Milestones M0–M7:** Completed and verified (Tooling, Playback Engine, Frameless UI, Playlist Drawer, Subtitles, Audio/Video Filters, Advanced Streaming/Capture).
  - **Milestones M0–M8:** Completed and verified (Tooling, Playback Engine, Frameless UI, Playlist Drawer, Subtitles, Audio/Video Filters, Advanced Streaming/Capture, Skin Engine Fidelity & Complete Theming).
  - **Upcoming Milestones:** Recommended **M9: Stability, Performance & Hardening** (awaiting user authorization) and **M10: Packaging & Cross-Platform Release Engineering**.
- **Automated Verification:** **18/18 CTest targets passing (100%)** covering unit logic, libmpv integration, GUI interactions, security boundaries, live sprite rendering, and multi-resolution application visual regression.

---

## Architecture Stack

| Subsystem | Technology / Library | Description |
|---|---|---|
| **Language Standard** | C++20 (`-std=c++20`) | RAII ownership (`std::unique_ptr`, `std::shared_ptr`), modern STL, zero raw owning pointers. |
| **GUI Framework** | Qt 6 (Core, Gui, Widgets, Network, Svg) | Custom frameless widgets, QStyleSheet dynamic theming, and dialog layouts. |
| **Playback Core** | `libmpv` (`mpv_create`, `mpv_render_context`) | Demuxing, decoding, audio/video synchronization, and hardware acceleration. |
| **Video Rendering** | `QOpenGLWidget` + OpenGL FBO | Direct `mpv_render_context` frame presentation onto an isolated OpenGL surface. |
| **Multimedia Processing** | FFmpeg (`avformat`, `avcodec`, `avutil`, `swscale`) | Codec profiling, stream inspection, and software frame conversions. |
| **Archive Ingestion** | `zlib` (minizip) | Memory-limited, Zip Slip-protected decompression of PotPlayer `.dsf` skins. |
| **State & Persistence** | SQLite + INI Serializer | `MediaInfo.sdb` schema for resume positions; `jonaki_settings.ini` for application settings. |
| **Subtitles** | `libass` (via `libmpv`) | Native ASS/SSA vector rendering, external subtitle auto-discovery, and sync offsets. |
| **Build System** | CMake (>= 3.24) with Ninja | MSYS2 UCRT64 toolchain on Windows; GCC/Clang on Linux. |

---

## Implemented Capabilities & Subsystems

### 1. Playback Engine & Hardware Acceleration
- **Format Support:** Local media playback across major video (MKV, MP4, AVI, WebM, TS, FLV) and audio (MP3, FLAC, AAC, OGG, WAV) containers.
- **Hardware Decoders:** Configured via `hwdec=auto-safe`, supporting D3D11VA, DXVA2, NVDEC, and VAAPI.
- **Playback Controls:** Frame stepping forward (`F`) and reverse (`D`), playback speed adjustment (0.2x to 3.0x with pitch correction), and A-B repeat looping (`[`, `]`, `\`) with boundary wrapping.
- **Resume Playback:** Automatic position saving to SQLite database and resume-from-last-position prompts.

### 2. Interface, Windowing & Context Menus
- **Frameless Window:** Custom borderless window matching PotPlayer default geometry (723 × 399) with Win32 `WM_NCHITTEST` edge resizing and DPI scaling.
- **Title Bar & Transport Controls:** 31px title bar with menu and window controls; bottom transport bar with seekbar, buffer progress, time indicators, and volume slider (0–100%) with mute toggle.
- **Context Menus:** Complete 886-entry menu hierarchy generated from clean-room JSON mapping (`menu_hierarchy.json`) based on PotPlayer English string catalogs.
- **Fullscreen & Auto-Hide:** Fullscreen toggle with mouse-idle timer auto-hiding controls during playback.

### 3. Playlist Drawer & History
- **Collapsible Drawer:** Right-docked playlist drawer (`F8`) expanding window geometry from 723px to 1003px.
- **Daum Playlist Format (`.dpl`):** Complete parser and serializer for PotPlayer `.dpl` playlist files.
- **Drag-and-Drop:** Recursive directory and multi-file drag-and-drop ingestion with queue management, shuffle, and repeat modes.

### 4. Subtitle Engine & OSD
- **Discovery & Tracking:** Automatic discovery of external subtitles (`.ass`, `.ssa`, `.srt`, `.vtt`, `.sub`, `.smi`) prioritized by language tag and format rank; embedded track enumeration and switching.
- **Interactive Sync:** Real-time subtitle delay adjustment (`<` and `>` hotkeys by 0.5s increments) and visibility toggling with on-screen display (OSD) feedback.
- **Preferences Integration:** Three-subpage configuration UI matching PotPlayer dialogs (`Preferences → Subtitles`): Language Priority (Dialog 368), Font & Styling (Dialog 353), and Sync & Placement (Dialog 374).

### 5. Audio & Video Processing
- **Audio Equalizer:** 10-band graphic equalizer (31 Hz to 16 kHz, -12 dB to +12 dB clamping) with instant filter updates.
- **Volume Normalization:** Dynamic audio normalizer filter (`dynaudnorm`) coexisting with equalizer.
- **Audio Sync:** Audio delay adjustment (`Shift+<` and `Shift+>`) by 0.05s increments.
- **Video Controls:** Aspect ratio overrides (Default, 16:9, 4:3, 16:10, 1:1, custom) and hardware/software deinterlacing (`Ctrl+I`).

### 6. Advanced Features
- **Network Streaming:** Playback of HTTP, HTTPS, HLS, and DASH streams with strict TLS certificate verification and sensitive query parameter redaction (AWS, Azure SAS, CloudFront, GCS).
- **Asynchronous Frame Capture:** Thread-safe, non-blocking frame snapshots to PNG/JPG (`Ctrl+E`) coordinated with application shutdown guards.

### 7. Unified Skin & Theme Engine
- **Common Intermediate Representation (`SkinThemeModel`):** Format-agnostic model decoupling skin parsing from GUI rendering.
- **Native JSON Theme Engine:** Versioned schema (`theme.json` v1.0) with semantic color tokens, SVG vector rendering, and three bundled clean-room themes: `default_dark`, `classic_navy`, and `clean_light`.
- **PotPlayer Skin Ingestion:** Secure extraction of `.dsf` archives (`DsfArchiveExtractor`) and XML parsing (`PotPlayerSkinCompiler`) with dynamic palette sampling (`PaletteSampler`).
- **Transactional Switching:** 7-step atomic theme switching with preflight validation and rollback to embedded fallback on error.
- **Preferences UI:** Dedicated management interface (`Preferences → General → Skin & Theme`, Dialog 376) with live thumbnail preview and theme importing.

---

## Current Limitations & Known Issues

1. **Skin Directive Coverage & Approximations (DEF-M8-01 Resolved in Wave 8.5):**
   Live 4-state bitmap sprite rendering is verified and operational across primary window controls (TitleBar and BottomControlBar buttons) via `SkinButton`. Unsupported, complex, or legacy PotPlayer directives (arbitrary script tags, non-standard embedded dialog overlays, complex composite scrollbars) gracefully fall back to native Qt stylesheet styling.
2. **Distribution Package Scope (DEF-M8-03):**
   The current release package (`dist/JonakiPlayer-Release-Windows/`) is a portable standalone directory bundle. An automated NSIS/MSI installer, Windows registry shell associations, and Authenticode code-signing are scheduled for Milestone M10.
3. **Non-Goals & Out-of-Scope Items:**
   Proprietary Daum/Kakao live broadcast streaming, live chat room protocols, and commercial advertising popups are explicit non-goals and will not be implemented.
4. **Platform Verification:**
   Windows 10/11 x64 is the primary tested environment. Linux platform code exists in `src/platform/`, but automated Linux CI test verification is scheduled for Milestone M9.
5. **Stability & Stress Profiling:**
   Long-duration (multi-hour) continuous playback, memory leak analysis via sanitizers, and corrupted media resilience are scheduled for Milestone M9.

---

## System Requirements & Prerequisites

### Windows (Primary Supported Development Environment)
- **Operating System:** Windows 10 or Windows 11 (64-bit).
- **Toolchain:** MSYS2 UCRT64 environment (`C:\msys64\ucrt64`).
- **Compiler:** GCC 14+ or Clang supporting C++20 (`/std:c++20` or `-std=c++20`).
- **Build Tools:** CMake (>= 3.24) and Ninja.
- **Required Libraries (MSYS2 UCRT64 packages):**
  - `mingw-w64-ucrt-x86_64-gcc`
  - `mingw-w64-ucrt-x86_64-cmake`
  - `mingw-w64-ucrt-x86_64-ninja`
  - `mingw-w64-ucrt-x86_64-qt6-base`
  - `mingw-w64-ucrt-x86_64-qt6-svg`
  - `mingw-w64-ucrt-x86_64-mpv`
  - `mingw-w64-ucrt-x86_64-ffmpeg`
  - `mingw-w64-ucrt-x86_64-zlib`

### Linux (Target Environment — Build Pending CI Verification)
- **Distributions:** Ubuntu 22.04+, Debian 12+, Arch Linux, Fedora 39+.
- **Packages:** `build-essential`, `cmake`, `ninja-build`, `qt6-base-dev`, `qt6-svg-dev`, `libmpv-dev`, `libavformat-dev`, `libavcodec-dev`, `libavutil-dev`, `libswscale-dev`, `zlib1g-dev`.

---

## Building JonakiPlayer

### Windows (MSYS2 UCRT64 + Ninja)

Open PowerShell and add the MSYS2 UCRT64 binaries to your session path:

```powershell
# 1. Add UCRT64 toolchain to PATH
$env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH

# 2. Configure CMake with Ninja
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release

# 3. Build the application and all test targets
cmake --build build

# 4. Run the full automated test suite (17 targets)
ctest --test-dir build --output-on-failure
```

---

## Running JonakiPlayer

### From the Build Directory

```powershell
$env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH
.\build\bin\JonakiPlayer.exe [options] [path_to_media_file_or_url]
```

### From the Standalone Portable Package

The standalone distribution package in `dist/JonakiPlayer-Release-Windows/` bundles all required Qt, libmpv, FFmpeg, and UCRT64 runtime libraries. It can be run on clean Windows systems without MSYS2:

```powershell
.\dist\JonakiPlayer-Release-Windows\JonakiPlayer.exe [path_to_media_file]
```

---

## Test Execution

JonakiPlayer uses CTest for automated unit, integration, and visual regression testing:

```powershell
# Run the complete test suite
$env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH
ctest --test-dir build --output-on-failure

# Run a specific test target (e.g., ThemeManagerTest or AppVisualRegressionTest)
ctest --test-dir build -R ThemeManagerTest --output-on-failure
ctest --test-dir build -R AppVisualRegressionTest --output-on-failure
```

---

## Repository Structure

```text
JonakiPlayer/
├── CMakeLists.txt              # Root build configuration
├── src/
│   ├── application/            # App entry point, lifecycle, single-instance guard
│   ├── core/                   # Logger, common types, event abstractions
│   ├── playback/               # IPlaybackEngine, MpvPlaybackEngine, audio/video filters
│   ├── video/                  # VideoOpenGLWidget (mpv_render_context via OpenGL FBO)
│   ├── audio/                  # Audio subsystem utilities and equalizer configurations
│   ├── subtitles/              # SubtitleManager (track discovery, auto-load, sync)
│   ├── playlist/               # DplPlaylistParser, PlaylistController, queue management
│   ├── network/                # UrlValidator, HTTPS streaming, query parameter redaction
│   ├── settings/               # SettingsManager (INI serialization, transactions)
│   ├── theme/                  # ThemeManager, NativeThemeLoader, ThemeManifest
│   ├── ui/                     # MainWindow, TitleBarWidget, BottomControlBar, PlaylistDrawer,
│   │                           # SkinRenderer, NinePatchRenderer, DsfArchiveExtractor,
│   │                           # PotPlayerSkinCompiler, SkinParser, PaletteSampler,
│   │                           # PreferencesDialog, OpenUrlDialog, ContextMenuBuilder
│   └── platform/               # Windows DWM / frameless window helpers; Linux stubs
├── tests/                      # 18 automated unit, integration, and GUI test targets
├── resources/
│   ├── themes/                 # Clean-room native JSON themes (default_dark, classic_navy, clean_light)
│   ├── icons/                  # Application and control glyph icons
│   └── reference/              # Clean-room string catalogs and menu hierarchy definitions
├── dist/
│   └── JonakiPlayer-Release-Windows/ # Standalone portable Windows release package
├── docs/                       # Architecture specs, reverse-engineering evidence, milestones
└── tools/                      # Standalone verification scripts and testing utilities
```

---

## Roadmap

| Milestone | Title | Focus Area | Status |
|---|---|---|---|
| **M0** | Project Initialization & Tooling | Toolchain verification, REA/GSD setup, persistent memory | Completed 🟢 |
| **M1** | PotPlayer Reconnaissance & Evidence | Command IDs, string catalogs, menu hierarchy mapping | Completed 🟢 |
| **M2** | Architecture & Playback Core | `IPlaybackEngine`, `libmpv` integration, OpenGL FBO surface | Completed 🟢 |
| **M3** | Main Interface Reconstruction | Frameless window, title bar, transport bar, context menu | Completed 🟢 |
| **M4** | Playlist & Interaction System | Playlist drawer (`F8`), `.dpl` parser, shortcuts, resume | Completed 🟢 |
| **M5** | Subtitle Engine & Styling | Discovery, auto-load, interactive sync, Preferences UI | Completed 🟢 |
| **M6** | Audio & Video Processing | 10-band EQ, `dynaudnorm`, aspect ratios, deinterlacing | Completed 🟢 |
| **M7** | Advanced Features | HTTPS streaming, async frame capture, A-B repeat | Completed 🟢 |
| **M8** | Skin Engine Fidelity & Theming | Common IR, JSON themes, `.dsf` ingestion, Preferences UI | Completed 🟢 |
| **M9** | Stability, Performance & Hardening | CPU/RAM profiling, 12h stress playback, ASan sanitization | Planned ⚪ *(Recommended)* |
| **M10** | Packaging & Cross-Platform Release | NSIS installer, Linux packages, release signing | Planned ⚪ |

---

## License

JonakiPlayer is clean-room engineered software distributed under the **GPL-3.0 / LGPL-3.0 Compatible** license. See [LICENSE](file:///F:/Projects/JonakiPlayer/LICENSE) for details. No copyrighted PotPlayer binaries, skins, or assets are included.
