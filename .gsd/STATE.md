---
updated: 2026-11-23T10:30:00+06:00
---

# Project State

## Current Position

**Milestone:** Milestone M10 — Packaging & Cross-Platform Release Engineering (IN PROGRESS)
**Phase:** Phase 10 - Packaging & Cross-Platform Release
**Wave:** Wave 10.4 — Cross-Platform CI, Release Automation & Remote CI Verification (COMPLETED / CI CONFIGURED)
**Status:** wave-completed (Wave 10.4 workflows configured and validated; Windows packaging scripts hardened; 3/3 workflow YAMLs validated with pure LF; 23/23 CTest targets passing 100%; awaiting Wave 10.5 Release Documentation & M10 Closure)
**Plan:** Milestone M10 Implementation Plan

## Last Action

- Completed and verified **Wave 10.4: Cross-Platform CI, Release Automation & Remote CI Verification**:
  1. **Windows Script CI-Runner Hardening:**
     - Refactored `tools/package_windows_release.py` to resolve MSYS2 UCRT64 toolchain paths dynamically (`resolve_msys_bin`) via `MINGW_PREFIX`, `MSYS2_ROOT`, or `shutil.which`.
     - Dynamically resolved `qoffscreen.dll` and `ISCC.exe` / `7z.exe`.
     - Updated `tools/verify_standalone_package.py` to output offscreen verification screenshots to isolated temporary test directories (zero tracked Git working tree mutations). Added `--evidence-dir` option.
  2. **Windows CI Workflow (`.github/workflows/windows-ci.yml`):**
     - Authored workflow on `windows-latest` setting up MSYS2 UCRT64, building Release with Ninja, running full 23-target CTest suite under `QT_QPA_PLATFORM=offscreen`, packaging portable ZIP (Deflate) + Inno Setup installer, executing `verify_standalone_package.py`, and uploading distribution artifacts.
  3. **Linux CI Packaging Jobs (`.github/workflows/linux-ci.yml`):**
     - Added `package-deb-debian12`: executes inside `container: debian:bookworm` ensuring pure Debian 12 ABI compatibility, builds Release, generates `.deb` via CPack with dynamic `CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON`, validates with `verify_linux_package.sh`, and uploads `.deb`.
     - Added `package-appimage-ubuntu2204`: executes on Ubuntu 22.04 (glibc 2.35 baseline), packages standalone AppImage via `linuxdeploy` and `linuxdeploy-plugin-qt` using `build_appimage.sh` (`APPIMAGE_EXTRACT_AND_RUN=1`), executes `--version` smoke test, and uploads AppImage.
  4. **Consolidated Release Pipeline (`.github/workflows/release.yml`):**
     - Orchestrates parallel builds across Windows x64, Debian 12 DEB, and Ubuntu 22.04 AppImage on `v*` tag pushes or manual `workflow_dispatch`.
     - Generates consolidated `SHA256SUMS.txt` covering all four binary distribution artifacts and creates a draft GitHub Release with attached assets and release notes.
  5. **Workflow Syntax & LF Validation:**
     - Authored `tools/validate_workflows.py` verifying valid YAML syntax, required top-level attributes, and pure Unix LF line endings across all 3 workflow definitions.
  6. **Local Standalone Packaging & Verification:**
     - Re-ran `package_windows_release.py --mode all` and `verify_standalone_package.py` locally on Windows; 100% pass with zero tracked file modifications.

## Next Steps

1. Present Wave 10.4 completion report to user.
2. Await user authorization before proceeding to **Wave 10.5: Release Documentation, Manual Debian Desktop / 2-Hour Soak Validation & M10 Closure** (user guide, changelog, Debian desktop validation, tag release `v0.1.0`).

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
| TDR-025 Standard Freedesktop Application Identity & Hicolor Icons | Reverse-DNS `org.jonakiplayer.JonakiPlayer`, `setDesktopFileName`, and 7 standard hicolor PNG sizes | 2026-11-23 | M10 Wave 10.3 |
| TDR-026 Dynamic Debian Shlibdeps & Linux RPATH Hygiene | `CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON` without hardcoded library versions, empty install RPATH | 2026-11-23 | M10 Wave 10.3 |
| TDR-027 Pure Debian 12 Containerized Packaging in CI | `container: debian:bookworm` for `.deb` creation to guarantee clean Debian 12 ABI dependencies | 2026-11-23 | M10 Wave 10.4 |
| TDR-028 Parallel Release Aggregation & Draft Release Safety | Parallel multi-platform builds with consolidated checksums and draft GitHub Releases | 2026-11-23 | M10 Wave 10.4 |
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
| TDR-025 Standard Freedesktop Application Identity & Hicolor Icons | Reverse-DNS `org.jonakiplayer.JonakiPlayer`, `setDesktopFileName`, and 7 standard hicolor PNG sizes | 2026-11-23 | M10 Wave 10.3 |
| TDR-026 Dynamic Debian Shlibdeps & Linux RPATH Hygiene | `CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON` without hardcoded library versions, empty install RPATH | 2026-11-23 | M10 Wave 10.3 |

## Blockers

*None.*

## Concerns

*None.*
