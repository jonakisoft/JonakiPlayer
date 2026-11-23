---
updated: 2026-11-23T09:40:00+06:00
---

# Project State

## Current Position

**Milestone:** Milestone M10 — Packaging & Cross-Platform Release Engineering (IN PROGRESS)
**Phase:** Phase 10 - Packaging & Cross-Platform Release
**Wave:** Wave 10.2 — Windows Portable Refinement & Installer Engineering (COMPLETED)
**Status:** wave-completed (Wave 10.2 fully completed & verified; portable ZIP and Inno Setup installer verified on sanitized PATH with 100% data isolation; 23/23 CTest targets passing 100%; awaiting user authorization for Wave 10.3)
**Plan:** Milestone M10 Implementation Plan

## Last Action

- Completed and verified **Wave 10.2: Windows Portable Refinement & Installer Engineering**:
  1. **Third-Party Licensing & Notices:**
     - Created root `LICENSE` containing GNU General Public License v3.0 full legal text.
     - Authored `packaging/THIRD_PARTY_NOTICES.txt` documenting Qt 6 (LGPLv3/GPLv3), libmpv (GPLv2+/LGPLv2.1+), FFmpeg and MSYS2 codecs, SQLite (Public Domain), zlib, OpenSSL, MinGW runtime with GCC exception, upstream MSYS2 source offer terms, and TDR-011 clean-room disclaimer.
  2. **Canonical Staging Pipeline (`stage-windows-x64`):**
     - Refactored `tools/package_windows_release.py` to support `--mode [stage|portable|installer|all]`, `--build-dir`, and `--dist-dir`, dynamically extracting version from `CMakeLists.txt`.
     - Stages executable, runs `windeployqt`, bundles `platforms/qoffscreen.dll`, copies clean-room themes into `<stage>/themes/` (eliminating redundant `resources/themes/`), bundles licenses, and resolves 147 transitive non-system runtime DLLs via `objdump -p` from MSYS2 UCRT64.
     - Strict `TDR-011` audit verifies zero reference assets or proprietary formats exist in staging.
  3. **Portable ZIP Distribution:**
     - Generated `dist/JonakiPlayer-0.1.0-windows-x64-portable.zip` (95.79 MB) compressed via 7-Zip (`lzma2`).
     - Contains standalone runtime and root `portable.flag` marker.
  4. **Inno Setup 6 Installer:**
     - Authored `packaging/windows/jonaki.iss` and compiled `dist/JonakiPlayer-0.1.0-windows-x64-setup.exe` (69.85 MB) using Inno Setup 6.7.3.
     - Configured 64-bit Windows 10+, per-user default `PrivilegesRequired=lowest` with elevation override, modern wizard style, opt-in video/audio file associations, desktop shortcut task, and data-preserving uninstaller.
  5. **Cryptographic Checksums:**
     - Produced `dist/SHA256SUMS.txt` documenting SHA-256 for all distribution artifacts.
  6. **Automated Isolated-PATH Verification Suite:**
     - Upgraded `tools/verify_standalone_package.py` validating SHA-256 integrity, portable extraction and execution on sanitized PATH (`PATH=<extracted>;C:\Windows\System32...`) with isolated fake APPDATA (proving 100% data routing to `data/` with 0 bytes written to APPDATA), silent installer lifecycle (`/VERYSILENT /CURRENTUSER`), standard APPDATA data routing, in-place upgrade sentinel data preservation, and clean uninstallation removing binaries while preserving user database/configs.
  7. **Full Regression Verification:**
     - 23/23 CTest targets passing 100% in 166.18s with zero regressions.

## Next Steps

1. Present Wave 10.2 completion report to user.
2. Await user authorization before proceeding to **Wave 10.3: Linux Release Readiness & Packaging Engineering** (desktop file, AppStream metainfo, CMake install rules, CPack deb/rpm/tarball, CI packaging).

## Active Decisions

| Decision | Choice | Made | Affects |
|---|---|---|---|
| TDR-001 Architecture Stack | C++20 + Qt6 + CMake + libmpv + FFmpeg | 2026-11-09 | All phases |
| TDR-002 Skin Engine | Clean-room Qt XML skin parser & spritesheet renderer | 2026-11-09 | M3, M4, M8 |
| TDR-003 Playback Decoupling | Abstract `IPlaybackEngine` interface | 2026-11-09 | M2, M5, M6 |
| TDR-004 Windows Toolchain | MSYS2 UCRT64 toolchain | 2026-11-09 | Build & test workflows |
| TDR-005 Video Surface Architecture | `QOpenGLWidget` + `mpv_render_context` (OpenGL FBO) | 2026-11-09 | M2, M3, M6 |
| TDR-006 Frameless Window Integration | Win32 `WM_NCHITTEST` + Qt frameless widget hierarchy | 2026-11-09 | M3, M4 |
| TDR-007 Playlist & Resume Schema | Daum `.dpl` parser + SQLite `MediaInfo.sdb` | 2026-11-09 | M4, M7 |
| TDR-008 Subtitle & OSD Pipeline | `libmpv` native `libass` + OSD overlay via `show-text` | 2026-11-09 | M5, M6 |
| TDR-009 Filter Chain Management | Unified `applyAudioFilters()` managing EQ and dynaudnorm | 2026-11-09 | M6, M7 |
| TDR-010 Common Skin & Theme IR | Unified `SkinThemeModel` IR + single `SkinRenderer` pipeline | 2026-11-12 | M8 |
| TDR-011 Clean-Room Reference Isolation | Exclude reference spritesheets/assets from distribution packaging | 2026-11-12 | M8, M10 |
| TDR-012 Secure Archive Extraction | Defense-in-depth Zip Slip, bomb ratio & duplicate protection in `DsfArchiveExtractor` | 2026-11-15 | M8 |
| TDR-013 Nine-Patch & Multi-State Blitting | Decoupled `NinePatchRenderer` & `SkinThemeModel` driving Qt painting | 2026-11-15 | M8 |
| TDR-014 Native JSON Theme Engine & ThemeManager | `theme.json` schema v1.0 + transactional 7-step switching with atomic rollback | 2026-11-15 | M8 |
| TDR-015 Application Palette & OSD Sync | `applyApplicationPalette` + `MpvPlaybackEngine::setOsdColors` | 2026-11-16 | M8 |
| TDR-016 Symlink & Vector Sanitization | Rejection of symlinks/junctions + XML entity/script filtering in SVGs | 2026-11-16 | M8 |
| TDR-017 Standalone Windows Distribution | Transitive DLL dependency packaging via `objdump` and `windeployqt` | 2026-11-16 | M8, Release |
| TDR-018 Live Multi-State SkinButton | `SkinButton` widget bridging `SkinRenderer` sprite blitting to live Qt controls | 2026-11-17 | M8 Wave 8.5 |
| TDR-019 Non-Destructive Git Integrity Restoration | Direct commit fetch from remote origin resolving loose object loss without rebase/grafts | 2026-11-18 | Repo integrity |
| TDR-020 Single-Source Versioning & Build Manifest | CMake `project(VERSION)` driving `Version.h.in`, `jonaki.rc.in`, and `--version` | 2026-11-23 | M10 Wave 10.1 |
| TDR-021 Centralized Path Resolution & Portable Mode | `AppPaths` 3-tier resolution: `portable.flag`, local INI, or `AppDataLocation` | 2026-11-23 | M10 Wave 10.1 |
| TDR-022 Cross-Platform Single-Instance IPC | `SingleInstanceGuard` using `QLocalServer`/`QLocalSocket` with automated test bypass | 2026-11-23 | M10 Wave 10.1 |
| TDR-023 Canonical Windows Staging Architecture | Staging directory `dist/stage-windows-x64/` with single `themes/` and clean-room audit | 2026-11-23 | M10 Wave 10.2 |
| TDR-024 Per-User Default Inno Setup Engineering | Inno Setup 6 installer with `PrivilegesRequired=lowest`, opt-in associations, and data-preserving uninstall | 2026-11-23 | M10 Wave 10.2 |

## Blockers

*None.*

## Concerns

*None.*
