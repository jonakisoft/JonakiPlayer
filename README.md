# JonakiPlayer

> Autonomous Cross-Platform PotPlayer Reimplementation for Windows and Linux.

[![Version](https://img.shields.io/badge/version-0.1.5-blue.svg)](https://github.com/jonakisoft/JonakiPlayer/releases)
[![License: GPL-3.0](https://img.shields.io/badge/License-GPL--3.0-green.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](https://en.cppreference.com/w/cpp/20)
[![Qt](https://img.shields.io/badge/Qt-6.2%2B-brightgreen.svg)](https://www.qt.io/)
[![libmpv](https://img.shields.io/badge/libmpv-2.x-orange.svg)](https://mpv.io/)
[![Tests](https://img.shields.io/badge/tests-23%2F23%20passed-success.svg)](tests/)

---

## Overview

**JonakiPlayer** is an open-source, clean-room desktop multimedia player architected to faithfully replicate the visual aesthetics, interaction model, workflow mechanics, and feature breadth of **Daum/Kakao PotPlayer** across modern operating systems (Windows 10/11 and Linux).

The project is developed using an evidence-driven engineering approach powered by:
- **REA** ([Reverse Engineer Anything](https://github.com/morluto/rea)) for reference behavior inspection, binary resource auditing, and architectural validation.
- **GSD** ([Get Shit Done for Antigravity](https://github.com/toonight/get-shit-done-for-antigravity)) for rigorous specification, phase planning, atomic task execution, and empirical verification.

---

## Core Principles

- **Visual & Behavioral Fidelity:** Reconstructs the recognizable PotPlayer interface (skins, frameless windowing, timeline seekbar, transport bar, control box, context menus, playlist drawer) without simplifying into generic flat player widgets.
- **Clean-Room Implementation (`TDR-011`):** Zero proprietary PotPlayer source code or binary assets are included. All layouts, models, engines, and parsers are independently created based on observable evidence and clean-room specifications.
- **High Performance:** Native C++20 core integrated with `libmpv` and `FFmpeg` for hardware-accelerated playback (DXVA2/D3D11VA/VAAPI/NVDEC), low memory footprint, and low latency.
- **Cross-Platform Abstraction:** Core architecture supports both Windows 10/11 (WASAPI, Direct3D, DWM frameless windowing) and Linux (PipeWire/PulseAudio, Wayland/X11, MPRIS via D-Bus), with platform-specific code isolated in `src/platform/`.

---

## Current Project Status

- **Version:** `0.1.5` (Production-Ready Release).
- **Milestone & Parity Progress:** **Milestones M0 through M10 and Rounds 1–8 PotPlayer Gap & Bug Remediation are COMPLETED and verified.**
- **Automated Verification:** **23/23 CTest targets passing (100%)** on Windows (MSYS2 UCRT64) and Linux (Ubuntu 22.04/24.04 GCC & Clang, Debian 12, UBSan, ASan + LSan, and TSan), alongside standalone Windows package (`setup.exe` + portable ZIP), Debian `.deb`, and Linux `AppImage` CI verification.
- **Documentation & Release History:** User guide is available in [docs/user-guide/installation-and-usage.md](docs/user-guide/installation-and-usage.md). Full release history is in [CHANGELOG.md](CHANGELOG.md), and initial M10 release notes are in [docs/releases/v0.1.0-release-notes.md](docs/releases/v0.1.0-release-notes.md).

---

## Distribution Packages

| Package | Format | Description |
|---|---|---|
| **Windows Installer** | `JonakiPlayer-0.1.5-windows-x64-setup.exe` | Inno Setup 6 installer with per-user/all-users install, shortcuts, and opt-in media file associations. |
| **Windows Portable** | `JonakiPlayer-0.1.5-windows-x64-portable.zip` | Standalone portable ZIP with `portable.flag` routing data to `data/` without `%APPDATA%` writes. |
| **Debian / Ubuntu** | `jonakiplayer_0.1.5_amd64.deb` | Native `.deb` package with XDG desktop launcher, hicolor icons, and Wayland application ID. |
| **Linux AppImage** | `JonakiPlayer-0.1.5-x86_64.AppImage` | Standalone universal 64-bit Linux executable bundling Qt 6 runtimes. |

---

## Architecture Stack

| Subsystem | Technology / Library | Description |
|---|---|---|
| **Language Standard** | C++20 (`-std=c++20`) | RAII ownership (`std::unique_ptr`, `std::shared_ptr`), modern STL, zero raw owning pointers. |
| **GUI Framework** | Qt 6 (Core, Gui, Widgets, Network, OpenGL, OpenGLWidgets, optional DBus) | Custom frameless widgets, dynamic theming, dialogs, and cross-platform UI chrome. |
| **Playback Core** | `libmpv` (`mpv_create`, `mpv_render_context`) | Demuxing, decoding, audio/video synchronization, and hardware acceleration. |
| **Video Rendering** | `QOpenGLWidget` + OpenGL FBO | Direct `mpv_render_context` frame presentation onto an isolated OpenGL surface. |
| **Multimedia Processing** | FFmpeg (`libavformat`, `libavcodec`, `libavutil`, `libswscale`) | Duration probing, hover thumbnail extraction, contact sheets, and stream inspection. |
| **Archive Ingestion** | `zlib` | Memory-limited, Zip-Slip-protected decompression of PotPlayer `.dsf` skins. |
| **State & Persistence** | SQLite + INI Serializer | `MediaInfo.sdb` schema for resume positions; `JonakiPlayer.ini` for application settings. |
| **Subtitles** | `libass` (via `libmpv`) | Native ASS/SSA rendering, external subtitle auto-discovery, conversion, and sync offsets. |
| **Packaging & CI** | CMake, CPack, Inno Setup, linuxdeploy, GitHub Actions | Multi-platform packaging and automated build, sanitizer, and package verification CI. |

---

## Implemented Capabilities & Subsystems

### 1. Playback Engine & Hardware Acceleration
- **Format Support:** Local media playback across major video (MKV, MP4, AVI, WebM, TS, FLV) and audio (MP3, FLAC, AAC, OGG, WAV) containers.
- **Hardware Decoders:** Configured via `hwdec=auto-safe`, supporting D3D11VA, DXVA2, NVDEC, and VAAPI with automatic software fallback and decoder priority selection.
- **Playback Controls:** Frame stepping forward (`F`) and reverse (`D`), speed adjustment (`0.1x–5.0x` engine; `0.2x–4.0x` Control Box slider) with pitch correction (`Shift+K` stretch toggle), finite and sequential A-B repeat (`[`, `]`, `\`, fine `0.1s` shifts, `Shift+\` `AbRepeatListDialog`, `Alt+\` Marked Section), and chapter/scene navigation (`G` Jump-to-Time, `H` `ChapterBookmarkDialog`, `Shift+Z` / `Alt+Z` `SceneBrowserDialog`).
- **Resume Playback:** Automatic position persistence to SQLite (`MediaInfo.sdb`) with CUE sub-track isolation and startup resume/play-last options.

### 2. Interface, Windowing, Dialogs & CLI
- **Frameless Window:** Custom borderless window matching PotPlayer default geometry (723 x 399) with DPI-scaled Win32 `WM_NCHITTEST` edge resizing, Always-on-Top (`Ctrl+T` in-place `SetWindowPos`), opacity presets, window snapping, and Boss Key minimize/hide.
- **Title Bar, Transport & Control Box:** 31px title bar with caption and fullscreen buttons; 40px flush bottom transport strip with buffered seekbar, chapter ticks, hover FFmpeg thumbnail popups, volume boost (0–200%), and floating 4-tab `ControlBoxDialog` (`F7`).
- **Inspectors & Navigators:** Tabbed `MediaInfoDialog` (`Ctrl+F1`), `FileNavigatorDialog` (`F12`), `PreferencesDialog` (`F5`) with live filter & hotkey conflict banner, and `OpenUrlDialog` (`Ctrl+U`).
- **Tray, Menus & CLI Parity:** Full PotPlayer-structured context menus (`ContextMenuBuilder`), configurable `TrayBehavior`, editable 65+ action `ActionManager` (`DisableDefaultHotkeys` option), and PotPlayer CLI flags (`/new`, `/current`, `/simple`, `/insert`, `/autoplay`, `config=<name>`, `/cap`, `/seek=`, `/sub=`, `/aud=`, `/volume=`).

### 3. Playlist Drawer, Albums & Favorites
- **Collapsible Drawer:** Right-docked playlist drawer (`F8`) with live filter (`Ctrl+S`), drag-and-drop row reordering, multi-tab `.dpl` playlist albums, Favorites, `Playback Queue` (`Alt+Q`), undo (`Ctrl+Z`), played badge indicators, and optional `AutoHide`.
- **Playlist Formats:** Full loading across `.dpl` (Daum Playlist), `.m3u` / `.m3u8`, `.pls`, `.asx` / `.wax`, `.wpl` / `.zpl`, `.cue` (track slicing), and `.xspf`, plus `.pbf` bookmark sidecars (`BookmarkManager`).
- **Folder & File Policy:** Configurable 3-way `When Files Opened` policy (`SelectedOnly`, `SimilarFiles`, `AllMediaFiles`), recursive directory loading, and asynchronous FFmpeg duration probing.

### 4. Subtitle Engine & OSD
- **Formats & Discovery:** Auto-discovery and embedded selection across `.ass`, `.ssa`, `.srt`, `.vtt`, `.sub`, `.smi`, `.lrc`, and `.rt`, plus UTF-8 BOM and UTF-16LE/BE decoding and secondary subtitles (`Alt+Shift+L`).
- **Editing, Export & Placement:** Interactive sync (`<` / `>`, numeric ms dialog), `SubtitleBrowserDialog` (`Alt+E`), save / save-as / video-name save / FPS conversion (`Alt+S`, `Ctrl+Alt+S`, `Ctrl+Shift+S`), horizontal/vertical spacing (`Alt+Num+4/6/2/8`), fade effect, conditional bottom margin, and multi-subpage `Preferences -> Subtitles`.

### 5. Audio & Video Processing Filters
- **Audio:** 10-band graphic equalizer with custom presets, dynamic volume normalization (`dynaudnorm`, `loudnorm`, `acompressor`), stereo left/right balance (`-1.0..+1.0`), 6 audio effects, output device selection & S/PDIF passthrough, audio delay sync (`Shift+<` / `Shift+>`), and audio visualization modes (`Spectrum Bars`, `Waveform`, `Floating Peak Bars`).
- **Video & Shaders:** `25` bundled clean-room GLSL shaders (`resources/shaders/`) with `ShaderStackDialog` (`Shift+P` / `Ctrl+Alt+P`) `PREKERNEL`/`OUTPUT` stage separation, `FilterManagerDialog` (`Ctrl+F`), `ExtendCropDialog` (`Ctrl+Shift+Q`), FFmpeg video filters (`Deband`, `Gradual Denoise`, `Motion Blur`, deinterlacing), HDR tone-mapping, 3D modes (`Swap L/R` & filename tag auto-detection), `360° VR` equirectangular pan/zoom, and auto-rotation.

### 6. Streaming & Frame Capture
- **Network Streaming:** Playback of HTTP, HTTPS, HLS, DASH, and additional streaming schemes (`ftp`, `ftps`, `dav`, `davs`, `udp`, `rtp`, `smb`) with custom HTTP header configuration, strict TLS certificate verification, and sensitive query parameter redaction.
- **Capture & Recording:** Thread-safe asynchronous snapshots (`Ctrl+E`, PNG/JPG/BMP, `IncludeSubtitles`, `StoreInMediaFolder`, filename templates), sequential capture (`Ctrl+G`), 4x4 thumbnail contact sheets (`Alt+N`), stream recording, and audio-only recording (`Shift+G`).

### 7. Unified Skin & Theme Engine
- **Common Intermediate Representation (`SkinThemeModel`):** Format-agnostic model decoupling skin parsing from GUI rendering, paired with 3 bundled clean-room JSON themes (`default_dark`, `classic_navy`, `clean_light`) and atomic rollback switching (`ThemeManager`).
- **PotPlayer Skin & Audio/Touch Ingestion:** Zip-Slip-protected `.dsf` extraction (`DsfArchiveExtractor`), XML layout compilation (`PotPlayerSkinCompiler`, `NinePatchRenderer`), `AudioSkin.xml` Compact Audio Mode (`Alt+M`), and `TouchTop`/`TouchBottom` touch mode (`Skin/TouchMode`).

### 8. Release Engineering & Desktop Integration
- **Single-Source Versioning:** Version `0.1.5` defined in `CMakeLists.txt` feeding generated `src/core/Version.h`, `JonakiApplication::applicationVersion()`, CLI `--version`, Windows PE resource metadata, and AppStream metadata.
- **3-Tier Data Routing & Portable Mode:** Centralized `AppPaths` subsystem activating portable mode via `portable.flag`, routing all user data to local `data/` without `%APPDATA%` writes.
- **Windows & Linux Desktop Integration:** Embedded Windows `PerMonitorV2` / `longPathAware` manifest, `SingleInstanceGuard` IPC, reverse-DNS Linux ID `org.jonakiplayer.JonakiPlayer`, XDG desktop entry, AppStream `.metainfo.xml`, 7 hicolor icon sizes, and `MprisController` (`Qt6::DBus`).

---

## System Requirements & Prerequisites

### Windows (MSYS2 UCRT64 Development Environment)
- **Operating System:** Windows 10 or Windows 11 (64-bit).
- **Toolchain:** MSYS2 UCRT64 environment (`C:\msys64\ucrt64`).
- **Compiler:** GCC 14+ or Clang supporting C++20.
- **Build Tools:** CMake (>= 3.24) and Ninja.
- **Required Libraries:** `mingw-w64-ucrt-x86_64-gcc`, `mingw-w64-ucrt-x86_64-cmake`, `mingw-w64-ucrt-x86_64-ninja`, `mingw-w64-ucrt-x86_64-qt6-base`, `mingw-w64-ucrt-x86_64-mpv`, `mingw-w64-ucrt-x86_64-ffmpeg`, `mingw-w64-ucrt-x86_64-sqlite3`, `mingw-w64-ucrt-x86_64-zlib`, `mingw-w64-ucrt-x86_64-binutils`, `mingw-w64-ucrt-x86_64-pkgconf`.

### Linux (Target Build Environment)
- **Distributions:** Ubuntu 22.04+, Debian 12+, Fedora 39+, Arch Linux.
- **Packages (Debian/Ubuntu):** `build-essential`, `cmake`, `ninja-build`, `pkg-config`, `qt6-base-dev`, `qt6-base-dev-tools`, `libgl1-mesa-dev`, `libglx-dev`, `libegl1-mesa-dev`, `libmpv-dev`, `libavformat-dev`, `libavcodec-dev`, `libavutil-dev`, `libswscale-dev`, `libsqlite3-dev`, `zlib1g-dev`, `libxkbcommon-dev`.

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

### Linux (Ubuntu / Debian + Ninja)

```bash
# 1. Configure CMake with Ninja
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_STANDARD=20

# 2. Build the application and all test targets
cmake --build build -j "$(nproc)"

# 3. Generate synthetic test fixtures and run CTest (23 targets)
python3 tools/generate_fuzzed_media.py
python3 tools/generate_benchmark_media.py
ctest --test-dir build --output-on-failure
```

### Packaging Windows Releases

```powershell
# Build both portable ZIP and Inno Setup installer
python tools/package_windows_release.py --mode all

# Run isolated-PATH standalone verification suite
python tools/verify_standalone_package.py
```

### Packaging Linux Releases

```bash
# Debian (.deb) via CPack
cmake --build build --target all
(cd build && cpack -G DEB)

# Portable x86_64 AppImage via linuxdeploy
export APPIMAGE_EXTRACT_AND_RUN=1
bash packaging/linux/build_appimage.sh --build-dir build --dist-dir dist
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
.\JonakiPlayer-0.1.5-windows-x64-portable\JonakiPlayer.exe [options] [path_to_media_or_url]
```

---

## Automated Test Execution

JonakiPlayer uses CTest across 23 automated unit, integration, GUI, and release readiness suites:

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
│   ├── playback/               # IPlaybackEngine, MpvPlaybackEngine, async filters & loops
│   ├── video/                  # VideoOpenGLWidget (mpv_render_context FBO), ThumbnailExtractor
│   ├── audio/                  # Audio presets and equalizer configurations
│   ├── subtitles/              # SubtitleManager (discovery, auto-load, sync, parsing)
│   ├── playlist/               # DplPlaylistParser, PlaylistController, BookmarkManager, ResumeStore
│   ├── network/                # UrlValidator, HTTPS streaming, query parameter redaction
│   ├── settings/               # SettingsManager (INI serialization, SettingsTransaction)
│   ├── theme/                  # ThemeManager, NativeThemeLoader, ThemeManifest
│   ├── ui/                     # MainWindow, TitleBarWidget, BottomControlBar, PlaylistDrawer,
│   │                           # ControlBoxDialog, ShaderStackDialog, ExtendCropDialog,
│   │                           # ChapterBookmarkDialog, SceneBrowserDialog, AbRepeatListDialog,
│   │                           # FileNavigatorDialog, SubtitleBrowserDialog, MediaInfoDialog,
│   │                           # FilterManagerDialog, PreferencesDialog, SkinRenderer, DsfArchiveExtractor
│   └── platform/               # PlatformWindowHelper, PlatformScreensaver, PlatformSystemInfo, MprisController
├── tests/                      # 23 automated unit, integration, and GUI test targets
├── resources/
│   ├── shaders/                # 25 bundled clean-room GLSL pixel/upscaling shaders
│   ├── themes/                 # Clean-room native JSON themes (default_dark, classic_navy, clean_light)
│   ├── icons/                  # Application icons, Win32 resource scripts, and manifest
│   └── reference/              # Clean-room string catalogs and menu hierarchy definitions
├── packaging/
│   ├── windows/                # Inno Setup 6 installer script (jonaki.iss)
│   ├── linux/                  # XDG desktop file, AppStream metainfo, hicolor icons, AppImage & verify scripts
│   └── THIRD_PARTY_NOTICES.txt # Comprehensive open-source software notices and licenses
├── .github/workflows/          # Cross-platform CI and release workflows (windows, linux, release)
├── docs/                       # Architecture specs, reverse-engineering evidence, parity audits, user guide
└── tools/                      # Packaging, validation, fixture generation, and standalone verification scripts
```

---

## Roadmap

| Milestone | Title | Focus Area | Status |
|---|---|---|---|
| **M0** | Project Initialization & Tooling | Toolchain verification, REA/GSD setup, persistent memory | Completed |
| **M1** | PotPlayer Reconnaissance & Evidence | Command IDs, string catalogs, menu hierarchy mapping | Completed |
| **M2** | Architecture & Playback Core | `IPlaybackEngine`, `libmpv` integration, OpenGL FBO surface | Completed |
| **M3** | Main Interface Reconstruction | Frameless window, title bar, transport bar, context menu | Completed |
| **M4** | Playlist & Interaction System | Playlist drawer (`F8`), `.dpl` parser, shortcuts, resume | Completed |
| **M5** | Subtitle Engine & OSD System | Discovery, auto-load, interactive sync, Preferences UI | Completed |
| **M6** | Audio & Video Processing | 10-band EQ, `dynaudnorm`, aspect ratios, deinterlacing | Completed |
| **M7** | Advanced Features & Remediation | Streaming URLs, capture safety, HWDEC selection, preferences | Completed |
| **M8** | Skin Engine Fidelity & Unified Theming | Common IR, JSON themes, `.dsf` ingestion, Preferences UI | Completed |
| **M9** | Stability, Performance & Hardening | Graceful shutdown, telemetry, crash resilience, CTest & sanitizers | Completed |
| **M10** | Packaging & Release Engineering | Single-source versioning, portable ZIP, Inno installer, CPack DEB, AppImage, CI | Completed |

---

## License

JonakiPlayer is free and open-source software distributed under the **GNU General Public License v3.0 (GPL-3.0)**. See [LICENSE](LICENSE) for details.

In accordance with strict clean-room engineering (`TDR-011`), no copyrighted PotPlayer binaries, decompiled code, or proprietary skin assets are included. Third-party software notices and source code offers are documented in [packaging/THIRD_PARTY_NOTICES.txt](packaging/THIRD_PARTY_NOTICES.txt).
