# PROJECT_CONTEXT.md — Primary Project Context

> **Last Updated:** 2026-11-16  
> **Status:** Milestone M8 (Skin Engine Fidelity & Unified Theme Architecture) Completed & Verified

---

## 1. What is JonakiPlayer?

JonakiPlayer is an autonomous, clean-room, cross-platform reimplementation of **Daum/Kakao PotPlayer** targeting Windows 10/11 and Linux (X11 & Wayland). Its mission is to deliver the full PotPlayer desktop user experience — including its skin engine, frameless title bar, timeline controls, multi-track audio/subtitle switching, playlist sidebar, detailed preference tree, and keyboard/mouse configuration — powered by modern C++20, Qt 6, CMake, libmpv, and FFmpeg.

---

## 2. Current Development Stage & Milestones

- **Active Milestone:** **M8 — Skin Engine Fidelity & Unified Theme Architecture (Completed & Verified)**
- **Next Milestone:** **M9 — Core Subtitle Systems, Advanced ASS/SSA Styles & OSD (Awaiting Authorization)**
- **Overall Progress:** Milestones M0 through M8 completed and verified. Full application UI theming, Common Intermediate Representation (`SkinThemeModel`), unified Qt `SkinRenderer`, PotPlayer skin compiler (`.dsf` / XML), clean-room native JSON theme engine (`default_dark`, `classic_navy`, `clean_light`), dedicated theme preferences UI, standalone Windows release packaging, and automated visual regression test suite passing 100% across all 17 registered CTest targets.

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
| **M9** | Subtitle Engine Depth & ASS/SSA Styling | Pending | Advanced font attachment caching, karaoke timers, secondary subtitle tracks |
| **M10** | Release Engineering & Cross-Platform Distribution | Pending | Multi-platform installers, auto-updater, performance stress benchmarks |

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

1. Complete M0 initialization (finalize MSYS2 environment, build dependencies).
2. Commit M0 milestone artifacts to Git.
3. Advance to M1 (Extract and catalog full command IDs from PotPlayer's `English.ini` and `SimpleMenu.xml`).
4. Generate the formal `docs/feature-parity/feature-matrix.md`.

---

## 6. Critical Constraints & Guidelines

- **Planning Lock:** No substantial production code before `.gsd/SPEC.md` is `FINALIZED`.
- **Atomic Commits:** Every task must be verified with output or tests before committing.
- **Cross-Platform:** No Windows-specific API calls without abstraction (`src/platform/`).
