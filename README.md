# JonakiPlayer

> Autonomous Cross-Platform PotPlayer Reimplementation for Windows and Linux.

[![Version](https://img.shields.io/badge/version-0.1.4-blue.svg)](https://github.com/jonakisoft/JonakiPlayer/releases)
[![License: GPL-3.0](https://img.shields.io/badge/License-GPL--3.0-green.svg)](file:///F:/Projects/JonakiPlayer/LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](https://en.cppreference.com/w/cpp/20)
[![Qt](https://img.shields.io/badge/Qt-6.12.0-brightgreen.svg)](https://www.qt.io/)
[![libmpv](https://img.shields.io/badge/libmpv-2.6.0-orange.svg)](https://mpv.io/)
[![Tests](https://img.shields.io/badge/tests-23%2F23%20passed-success.svg)](file:///F:/Projects/JonakiPlayer/tests/)

---

## Overview

**JonakiPlayer** is an open-source, clean-room desktop multimedia player architected to faithfully replicate the visual aesthetics, interaction model, workflow mechanics, and feature breadth of **Daum/Kakao PotPlayer** across modern operating systems (Windows 10/11 and Linux).

The project is developed using an evidence-driven engineering approach powered by:
- **REA** ([Reverse Engineer Anything](https://github.com/morluto/rea)) for reference behavior inspection, binary resource auditing, and architectural validation.
- **GSD** ([Get Shit Done for Antigravity](https://github.com/toonight/get-shit-done-for-antigravity)) for rigorous specification, phase planning, atomic task execution, and empirical verification.

---

## Core Principles

- **Visual & Behavioral Fidelity:** Reconstructs the recognizable PotPlayer interface (skins, frameless windowing, timeline seekbar, transport bar, context menus, playlist drawer) without simplifying into generic flat player widgets.
- **Clean-Room Implementation (`TDR-011`):** Zero proprietary PotPlayer source code or binary assets are included. All layouts, models, engines, and parsers are independently created based on observable evidence and clean-room specifications.
- **High Performance:** Native C++20 core integrated with `libmpv` and `FFmpeg` for hardware-accelerated playback (DXVA2/D3D11VA/VAAPI/NVDEC), low memory footprint, and low latency.
- **Cross-Platform Abstraction:** Core architecture supports both Windows 10/11 (WASAPI, Direct3D, DWM frameless windowing) and Linux (PipeWire/PulseAudio, Wayland/X11), with platform-specific code isolated in `src/platform/`.

---

## Current Project Status

- **Version:** `0.1.4` (Production-Ready Release).
- **Milestone Progress:** **Milestones M0 through M10 are COMPLETED and empirically verified.**
- **Automated Verification:** **23/23 CTest targets passing (100%)** covering unit logic, libmpv integration, GUI interactions, security boundaries, live sprite rendering, theme management, multi-resolution visual regression, and release readiness.
- **User Guide & Documentation:** Complete user guide is available in [docs/user-guide/installation-and-usage.md](file:///F:/Projects/JonakiPlayer/docs/user-guide/installation-and-usage.md). Release notes are available in [docs/releases/v0.1.0-release-notes.md](file:///F:/Projects/JonakiPlayer/docs/releases/v0.1.0-release-notes.md).

---

## Distribution Packages

| Package | Format | Description |
|---|---|---|
| **Windows Installer** | `JonakiPlayer-0.1.4-windows-x64-setup.exe` | Inno Setup 6 installer with per-user/all-users install, shortcuts, and opt-in media file associations. |
| **Windows Portable** | `JonakiPlayer-0.1.4-windows-x64-portable.zip` | Standalone portable ZIP with `portable.flag` routing data to `data/` without `%APPDATA%` writes. |
| **Debian / Ubuntu** | `jonakiplayer_0.1.4_amd64.deb` | Native `.deb` package with XDG desktop launcher, hicolor icons, and Wayland application ID. |
| **Linux AppImage** | `JonakiPlayer-0.1.4-x86_64.AppImage` | Standalone universal 64-bit Linux executable bundling Qt 6 runtimes. |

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
| **State & Persistence** | SQLite + INI Serializer | `MediaInfo.sdb` schema for resume positions; `JonakiPlayer.ini` for application settings. |
| **Subtitles** | `libass` (via `libmpv`) | Native ASS/SSA vector rendering, external subtitle auto-discovery, and sync offsets. |
| **Packaging & CI** | CMake, CPack, Inno Setup, GitHub Actions | Multi-platform packaging and automated CI workflows for Windows and Linux. |

---

## Implemented Capabilities & Subsystems

### 1. Playback Engine & Hardware Acceleration
- **Format Support:** Local media playback across major video (MKV, MP4, AVI, WebM, TS, FLV) and audio (MP3, FLAC, AAC, OGG, WAV) containers.
- **Hardware Decoders:** Configured via `hwdec=auto-safe`, supporting D3D11VA, DXVA2, NVDEC, and VAAPI with automatic software fallback.
- **Playback Controls:** Frame stepping forward (`F`) and reverse (`D`), playback speed adjustment (0.2x to 3.0x with pitch correction), and A-B repeat looping (`[`, `]`, `\`).
- **Resume Playback:** Automatic position saving to SQLite database (`MediaInfo.sdb`) and resume prompts.

### 2. Interface, Windowing & Context Menus
- **Frameless Window:** Custom borderless window matching PotPlayer default geometry (723 × 399) with Win32 `WM_NCHITTEST` edge resizing and DPI scaling.
- **Title Bar & Transport Controls:** 31px title bar with menu and window controls; bottom transport bar with seekbar, buffer progress, time indicators, and volume slider (0–100%) with volume boost up to 200% and mute toggle.
- **Context Menus:** Clean-room right-click context menu hierarchy (`Open`, `Playback`, `Audio`, `Video`, `Subtitles`, `Playlist`, `Preferences`, `About`, `Exit`) aligned with the PotPlayer reference string catalog (`menu_hierarchy.json`).
- **Fullscreen & Auto-Hide:** Fullscreen toggle with mouse-idle timer auto-hiding controls during playback.

### 3. Playlist Drawer & History
- **Collapsible Drawer:** Right-docked playlist drawer (`F8`) expanding window geometry from 723px to 1003px.
- **Daum Playlist Format (`.dpl`):** Complete parser and serializer for PotPlayer `.dpl` playlist files, plus M3U/M3U8 playlist loading.
- **Drag-and-Drop:** Recursive directory and multi-file drag-and-drop ingestion with queue management, shuffle, and repeat modes.

### 4. Subtitle Engine & OSD
- **Discovery & Tracking:** Automatic discovery of external subtitles (`.ass`, `.ssa`, `.srt`, `.vtt`, `.sub`, `.smi`) prioritized by language tag and format rank; embedded track enumeration and switching.
- **Interactive Sync:** Real-time subtitle delay adjustment (`<` and `>` hotkeys by 0.5s increments) and visibility toggling with on-screen display (OSD) feedback.
- **Preferences Integration:** Three-subpage configuration UI matching PotPlayer dialogs (`Preferences → Subtitles`): Language Priority, Font & Styling, and Sync & Placement.

### 5. Audio & Video Processing
- **Audio Equalizer:** 10-band graphic equalizer (31 Hz to 16 kHz, -12 dB to +12 dB clamping) with instant filter updates.
- **Volume Normalization:** Dynamic audio normalizer filter (`dynaudnorm`) coexisting with equalizer.
- **Audio Sync:** Audio delay adjustment (`Shift+<` and `Shift+>`) by 0.05s increments.
- **Video Controls:** Aspect ratio overrides (Default, 16:9, 4:3, 16:10, 1:1, custom) and hardware/software deinterlacing (`Ctrl+I`).

### 6. Advanced Features & Streaming
- **Network Streaming:** Playback of HTTP, HTTPS, HLS, and DASH streams with strict TLS certificate verification and sensitive query parameter redaction (AWS, Azure SAS, CloudFront, GCS).
- **Asynchronous Frame Capture:** Thread-safe, non-blocking frame snapshots to PNG/JPG (`Ctrl+E`) coordinated with application shutdown guards.

### 7. Unified Skin & Theme Engine
- **Common Intermediate Representation (`SkinThemeModel`):** Format-agnostic model decoupling skin parsing from GUI rendering.
- **Native JSON Theme Engine:** Versioned schema (`theme.json` v1.0) with semantic color tokens, SVG vector rendering, and three bundled clean-room themes: `default_dark`, `classic_navy`, and `clean_light`.
- **PotPlayer Skin Ingestion:** Secure extraction of `.dsf` archives (`DsfArchiveExtractor`) and XML parsing (`PotPlayerSkinCompiler`) with dynamic palette sampling (`PaletteSampler`).
- **Transactional Switching:** 7-step atomic theme switching with preflight validation and rollback to embedded fallback on error.

### 8. Release Engineering & Desktop Integration (Milestone M10)
- **Single-Source Versioning:** Version `0.1.4` defined centrally in `CMakeLists.txt` feeding generated `src/core/Version.h`, `JonakiApplication::applicationVersion()`, CLI `--version`, and Windows PE resource metadata.
- **3-Tier Data Routing & Portable Mode:** Centralized `AppPaths` subsystem with automatic portable mode activation via `portable.flag`, writing all user data to local `data/` without `%APPDATA%` pollution.
- **Windows Application Manifest:** Embedded manifest declaring `PerMonitorV2` DPI awareness, Windows 10/11 compatibility GUIDs, Common Controls v6, and long path awareness.
- **Cross-Platform Single-Instance IPC:** Single-instance lock via `QLocalServer`/`QLocalSocket` forwarding media files to active window (`--new-instance` bypass).
- **Linux Desktop & Wayland Integration:** Reverse-DNS ID `org.jonakiplayer.JonakiPlayer`, XDG desktop entry, AppStream `.metainfo.xml`, 7 hicolor icon sizes, and Wayland application ID registration.

---

## System Requirements & Prerequisites

### Windows (MSYS2 UCRT64 Development Environment)
- **Operating System:** Windows 10 or Windows 11 (64-bit).
- **Toolchain:** MSYS2 UCRT64 environment (`C:\msys64\ucrt64`).
- **Compiler:** GCC 14+ or Clang supporting C++20.
- **Build Tools:** CMake (>= 3.24) and Ninja.
- **Required Libraries:** `mingw-w64-ucrt-x86_64-gcc`, `mingw-w64-ucrt-x86_64-cmake`, `mingw-w64-ucrt-x86_64-ninja`, `mingw-w64-ucrt-x86_64-qt6-base`, `mingw-w64-ucrt-x86_64-qt6-svg`, `mingw-w64-ucrt-x86_64-mpv`, `mingw-w64-ucrt-x86_64-ffmpeg`, `mingw-w64-ucrt-x86_64-zlib`.

### Linux (Target Build Environment)
- **Distributions:** Ubuntu 22.04+, Debian 12+, Fedora 39+, Arch Linux.
- **Packages:** `build-essential`, `cmake`, `ninja-build`, `qt6-base-dev`, `qt6-svg-dev`, `libmpv-dev`, `libavformat-dev`, `libavcodec-dev`, `libavutil-dev`, `libswscale-dev`, `zlib1g-dev`.

---

## Building JonakiPlayer

### Windows (MSYS2 UCRT64 + Ninja)

```powershell
# 1. Add UCRT64 toolchain to PATH
$env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH

# 2. Configure CMake with Ninja
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release

# 3. Build the application and all test targets
cmake --build build

# 4. Run the full automated test suite (23 targets)
ctest --test-dir build --output-on-failure
```

### Packaging Windows Releases

```powershell
# Build both portable ZIP and Inno Setup installer
python tools/package_windows_release.py --mode all

# Run isolated-PATH standalone verification suite
python tools/verify_standalone_package.py
```

---

## Running JonakiPlayer

### From the Build Directory
```powershell
$env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH
.\build\JonakiPlayer.exe [options] [path_to_media_or_url]
```

### From the Standalone Portable Package
```powershell
.\dist\JonakiPlayer-0.1.4-windows-x64-portable\JonakiPlayer.exe [options] [path_to_media_or_url]
```

---

## Automated Test Execution

JonakiPlayer uses CTest for automated unit, integration, visual regression, and release readiness testing:

```powershell
# Run the complete test suite (23 targets)
$env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH
ctest --test-dir build --output-on-failure

# Run a specific test target
ctest --test-dir build -R ReleaseReadinessTest --output-on-failure
```

---

## Repository Structure

```text
JonakiPlayer/
├── CMakeLists.txt              # Root build configuration and CPack packaging rules
├── src/
│   ├── application/            # App entry point, lifecycle, SingleInstanceGuard
│   ├── core/                   # Logger, common types, Version.h.in, AppPaths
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
├── tests/                      # 23 automated unit, integration, and GUI test targets
├── resources/
│   ├── themes/                 # Clean-room native JSON themes (default_dark, classic_navy, clean_light)
│   ├── icons/                  # Application and control glyph icons
│   └── reference/              # Clean-room string catalogs and menu hierarchy definitions
├── packaging/
│   ├── windows/                # Inno Setup 6 installer script (jonaki.iss) and manifest
│   ├── linux/                  # XDG desktop file, AppStream metainfo, hicolor icons, AppImage recipe
│   └── THIRD_PARTY_NOTICES.txt # Comprehensive open-source software notices and licenses
├── .github/workflows/          # Cross-platform CI and release workflows (windows, linux, release)
├── docs/                       # Architecture specs, reverse-engineering evidence, user guide, milestones
└── tools/                      # Standalone verification scripts and release packager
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
| **M9** | Stability, Performance & Hardening | Graceful shutdown, telemetry, crash resilience, 22 CTest targets | Completed 🟢 |
| **M10** | Packaging & Release Engineering | Single-source versioning, portable mode, Inno installer, CPack DEB, AppImage, CI | Completed 🟢 |

---

## License

JonakiPlayer is free and open-source software distributed under the **GNU General Public License v3.0 (GPL-3.0)**. See [LICENSE](file:///F:/Projects/JonakiPlayer/LICENSE) for details.

In accordance with strict clean-room engineering (`TDR-011`), no copyrighted PotPlayer binaries, decompiled code, or proprietary skin assets are included. Third-party software notices and source code offers are documented in [packaging/THIRD_PARTY_NOTICES.txt](file:///F:/Projects/JonakiPlayer/packaging/THIRD_PARTY_NOTICES.txt).
